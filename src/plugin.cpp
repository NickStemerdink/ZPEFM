#define NOMINMAX
#include "target.hpp"
#include "gesture.hpp"
#include <climits>
#include <mmsystem.h>
#include "version.h"
#ifdef ZPEFM_TEST
#include "fixture.hpp"
#endif
#include "hud.hpp"
#ifndef ZPEFM_COMBINED
#include "wheel.hpp"
#endif
#include "melee.hpp"
#include "pulse.hpp"

namespace {
using namespace zpefm;
constexpr Hash zpefmWeapon=0xE9578D10;
#ifdef ZPEFM_TEST
Fixture fixture;
#endif
bool items=false;
#ifdef ZPEFM_COMBINED
using melee::Tool;
Tool requested=Tool::none;
#endif
unsigned selectionSerial=0;
HMODULE pluginModule=nullptr;
bool cueStarted=false, chargePlaying=false;
Target held;
pulse::Wave wave;
bool modePressed=false,leftPressed=false;
bool grip=false, attack=false, tab=false, shoulder=false, cancel=false;
void onKey(DWORD k, WORD, BYTE, BOOL, BOOL alt, BOOL repeated, BOOL up) {
    if (k==VK_RBUTTON) grip=!up && !alt;
    if (k==VK_LBUTTON) attack=!up && !alt;
    if (k==VK_TAB) tab=!up && !alt;
    if (k==VK_GAMEPAD_LEFT_SHOULDER) shoulder=!up;
    if (!tab && !shoulder) items=false;
#ifdef ZPEFM_COMBINED
    melee::control(k,!up && !alt);
#endif
    if (alt || repeated || up) return;
    if (k==VK_LBUTTON) leftPressed=true;
#ifdef ZPEFM_COMBINED
    if (!items && (k=='1' || k=='2'))
        requested=k=='1' ? Tool::gravity : Tool::cable;
#else
    if (k=='1' && !tab && !shoulder) modePressed=true;
#endif
    if (k==VK_TAB || k==VK_GAMEPAD_LEFT_SHOULDER) ++selectionSerial;
    if ((tab || shoulder) && (k=='Q' || k==VK_GAMEPAD_RIGHT_SHOULDER || k==VK_XBUTTON2)) items=!items;
    if (k==VK_ESCAPE || k==VK_F4 || k==VK_F10 || k==VK_GAMEPAD_MENU) cancel=true;
#ifdef ZPEFM_TEST
    fixture.press(k);
#endif
}
void sound(const char* name, bool charge=false) {
    cueStarted=PlaySoundA(name,pluginModule,SND_RESOURCE|SND_ASYNC|SND_NODEFAULT);
    chargePlaying=charge && cueStarted;
    if (!cueStarted)
        zpefm::log("ZPEFM | sound unavailable %s",name);
}
void stopSound() {
    // Finish asynchronous resource access before ViceHook unloads the ASI.
    if (cueStarted) PlaySoundA(nullptr,nullptr,0);
    cueStarted=chargePlaying=false;
}
bool focused() {
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    return pid==GetCurrentProcessId();
}
bool onFoot(Ped player) {
    return exists(player) && CAM::IS_SCREEN_FADED_IN() && !ENTITY::IS_ENTITY_DEAD(player)
        && !TASK::IS_PED_CUFFED(player) && PED::IS_PED_ON_FOOT(player) && !PED::GET_VEHICLE_PED_IS_USING(player,FALSE).valid()
        && !PED::IS_PED_GETTING_INTO_A_VEHICLE(player) && !PED::IS_PED_RAGDOLL(player);
}

#ifndef ZPEFM_COMBINED
Hash selected(Ped ped) {
    alignas(16) Hash weapon[4]{};
    const bool ready=WEAPON::GET_CURRENT_PED_WEAPON(ped,reinterpret_cast<Any>(weapon),0,TRUE);
#ifdef ZPEFM_TEST
    fixture.weapon(ped,weapon[0],ready,tab || shoulder);
#endif
    return ready ? weapon[0] : 0;
}

#endif
#include "loadout.hpp"
#ifdef ZPEFM_COMBINED
#include "tools.hpp"
#endif

void release(Target& held, Ped ped) {
    held.resume();
    if (exists(ped) && held.valid(ped)) ENTITY::SET_ENTITY_VELOCITY(held.id,{});
    held={};
}

void beforeReload() {
    wave.clear();
    modePressed=leftPressed=false;
    if (held.id.valid()) release(held,PLAYER::PLAYER_PED_ID());
    stopSound();
#ifdef ZPEFM_COMBINED
    requested=Tool::none;
    melee::shutdown();
#endif
}

// Each actor may need several frames before physics accepts the impulse.
// Keep pending throws independent of new input, with no heap on the script fiber.
struct Flights {
    Throw pending[pulse::sections*pulse::hitsPerSection]{};
    unsigned count=0;

    void advance(Ped ped, const View& view, unsigned now, Entity recaptured={}) {
        for (unsigned i=0;i<count;) {
            auto& shot=pending[i];
            if (shot.actor.id!=recaptured) {
                shot.update(ped,view,now);
                if (shot.actor.id.valid()) { ++i; continue; }
            }
            pending[i]=pending[--count];
        }
    }

    void launch(const Target& target, Vector3 velocity, unsigned now) {
        // If every slot is busy, apply a direct impulse without a knockout.
        if (count==sizeof(pending)/sizeof(pending[0])) {
            ENTITY::SET_ENTITY_VELOCITY(target.id,velocity);
            return;
        }
        auto& next=pending[count];
        next.launch(target,velocity,now);
#ifdef ZPEFM_COMBINED
        if (next.hard && target.kind==Kind::person)
            melee::launchFall(target.id,target.key,now);
#endif
        if (next.actor.id.valid()) ++count;
    }
};

void run() {
    if (getGameVersion()!=1794606036u || !gameStoryKnown()) {
        logLine("ZPEFM | unsupported build");
        for (;;) WAIT(1000);
    }
    logLine("ZPEFM | loaded " ZPEFM_VERSION);
#ifdef ZPEFM_COMBINED
    logLine("ZPEFM pulse | ready, native melee slot, 1 for gravity / pulse, 2 for MAD");
#else
    logLine("ZPEFM pulse | ready, 1 toggles single / pulse");
#endif
    bool active=false,pulseMode=false;
#ifdef ZPEFM_COMBINED
    ToolSelection tools;
#else
    Loadout loadout;
#endif
    Gesture gesture;
    Target preview;
    held={};
    Motion motion;
    Pickup pickup;
    BlockedProp blocked;
    Vector3 sampledEye{},sampledAim{};
    // Keep the full wave's handoff queue off the script fiber stack.
    static Flights flights;
    flights.count=0;
    Trigger button;
    bool rampStarted=false;
    DWORD stable=0, lastTick=0;
#ifdef ZPEFM_COMBINED
    DWORD progressed=0;
#endif
    unsigned lastProbe=0, lastShot=0, previous=0;
    Ped owner{};
    for (;;) {
        WAIT(0);
        const auto wall=GetTickCount();
        const auto now=static_cast<unsigned>(MISC::GET_GAME_TIMER());
        const bool inFocus=focused();
#ifdef ZPEFM_COMBINED
        // Slow motion in the wheel may give two frames the same game time.
        // Only a sustained stop is a pause. The weapon still owns its inputs.
        if (now!=previous) progressed=wall;
        const bool interrupt=cancel || !inFocus || !lastTick || wall-lastTick>450 ||
                             (now==previous && wall-progressed>=120);
        const bool delayed=interrupt && !cancel && inFocus && lastTick && now!=previous;
#else
        const bool interrupt=cancel || !inFocus || !lastTick || wall-lastTick>450 || now==previous;
#endif
        lastTick=wall;
        previous=now;
        cancel=false;
        // Never replay keys typed while a menu, another weapon or MAD owned input.
        bool toggle=active && modePressed;
        bool gripDown=grip, fireDown=attack;
        const bool pressed=active && leftPressed;
        modePressed=leftPressed=false;
#ifdef ZPEFM_COMBINED
        const auto request=requested;
        requested=Tool::none;
#endif
        const bool wheel=tab || shoulder;
        if (!wheel) items=false;
        const auto ped=PLAYER::PLAYER_PED_ID();
        const bool changed=owner!=ped;
        using melee::Phase;
        const auto share=[&](Phase phase) {
            const auto tick=melee::partner();
            if (!tick) return false;
            const melee::Frame frame{ped,held.id,now,wall,phase,gripDown,fireDown};
            return tick(&frame)!=FALSE;
        };
        const auto disengage=[&] {
            wave.clear();
            if (changed) held.resume();
            else if (held.id.valid()) release(held,ped);
            if (chargePlaying) stopSound();
            rampStarted=false;
            if (active) logLine("ZPEFM | holstered");
            held=preview={};
            lastProbe=0;
            active=false;
            gesture={};
            lastShot=0;
            button.update(false,gripDown,fireDown,wall);
        };
        if (changed) {
#ifndef ZPEFM_COMBINED
            loadout={};
#endif
            blocked={};
        }
        if (changed || interrupt || !onFoot(ped)) {
            if (changed || !exists(ped) || ENTITY::IS_ENTITY_DEAD(ped) || TASK::IS_PED_CUFFED(ped))
                share(Phase::reset);
            else share(interrupt || !CAM::IS_SCREEN_FADED_IN() ? Phase::paused : Phase::holstered);
            flights.count=0;
#ifdef ZPEFM_COMBINED
            if (changed) tools={};
            else {
                if (delayed && !wheel && onFoot(ped)) tools.protectReturn(ped);
                tools.suspend();
            }
#else
            loadout.restore=0;
#endif
            disengage();
            stable=0;
            owner=ped;
            continue;
        }
        if (!stable) stable=wall;
        if (wall-stable<300) {
#ifdef ZPEFM_COMBINED
            if (!wheel) tools.protectReturn(ped);
#endif
            share(Phase::paused);
            button.update(false,gripDown,fireDown,wall);
            continue;
        }
#ifndef ZPEFM_COMBINED
        const Hash current=selected(ped);
#endif
        // An already released shot still belongs to this player when the
        // wheel opens or a different weapon is drawn.
        const auto finishShots=[&] {
            if (!flights.count) return;
            const auto view=camera(ped);
            if (view.valid()) flights.advance(ped,view,now);
            else flights.count=0;
        };
        if (wheel) {
            finishShots();
#ifdef ZPEFM_COMBINED
            tools.wheel(ped,wall,request,items,gripDown,fireDown);
#else
            loadout.restore=0;
#endif
            disengage();
#ifdef ZPEFM_COMBINED
            share(items ? Phase::items : Phase::wheel);
#else
            if (!share(items ? Phase::items : Phase::wheel) && !items) wheelHint();
#endif
            continue;
        }
#ifdef ZPEFM_COMBINED
        const bool equipped=tools.equipped(ped,wall,wall-stable,request,gripDown,fireDown,toggle);
        const auto phase=equipped ? Phase::equipped : Phase::holstered;
#else
        const bool updating=loadout.pending(ped,current,wall,wall-stable);
        // A grant can yield. Do not send stale inputs or entity handles.
        const bool equipped=!updating && current==zpefmWeapon;
        const auto phase=updating ? Phase::paused : equipped ? Phase::equipped : Phase::holstered;
#endif
#ifdef ZPEFM_COMBINED
        // Resolve a new grip before the spring solver runs. A taut cable
        // must never knock down or accelerate a body on its pickup frame.
        const bool delegated=(!equipped || melee::cableSelected()) && share(phase);
#else
        const bool delegated=share(phase);
#endif
        if (!equipped || delegated) {
            finishShots();
            lastTick=GetTickCount(); // Inventory grants may yield for several frames.
            disengage();
            continue;
        }
        if (!active) {
#ifdef ZPEFM_COMBINED
            pulseMode=false;
#endif
            active=true;
            logLine("ZPEFM | selected");
        }
        // Keep the keyboard-backed trigger bindings quiet as well.
        const bool tap=pressed && !fireDown && !button.wasDown;
#ifndef ZPEFM_COMBINED
        blockGameKey(VK_RBUTTON);
        blockGameKey(VK_LBUTTON);
        PLAYER::DISABLE_PLAYER_FIRING(PLAYER::GET_PLAYER_INDEX(),TRUE);
#endif
        blockGameKey('1');
        const View view=camera(ped);
        if (!view.valid()) {
#ifdef ZPEFM_COMBINED
            share(Phase::paused);
#endif
            flights.count=0;
            disengage();
            continue;
        }
#ifdef ZPEFM_TEST
        if (PED::IS_PED_SHOOTING(ped)) logLine("ZPEFM | ordinary shot detected");
        if (fixture.spawn(view)) continue;
#endif
        // Change modes only between gestures. A held object always uses
        // the normal throw, even when the empty-hand shot is a wave.
        if (toggle && !gripDown && !held.id.valid() && !button.pull && !button.wasDown && !button.charging) {
            pulseMode=!pulseMode;
            sound(pulseMode ? "MODE_UP" : "MODE_DOWN");
            preview={};
            logLine(pulseMode ? "ZPEFM pulse | wide" : "ZPEFM pulse | single");
        }
        const bool previouslyPulling=button.pull;
        const bool wide=pulseMode && !gripDown && !previouslyPulling && !held.id.valid();
        if (pulseMode && gripDown && !previouslyPulling && button.charging)
            button.charging=false; // A canceled wave must never launch a newly grabbed object.
        if (wide && tap && !wave.live) button.update(true,false,true,wall);
        button.update(!(wide && wave.live),gripDown,fireDown,wall);
        if (wide && button.fire) {
            wave.start(view,pulse::powerFor(button.chargeMs),now);
            sound("PULSE");
            lastShot=now;
            button.fire=false;
        }
        if (held.id.valid() && !pickup.refresh(held,ped,view,now,gripDown)) {
            held.resume();
            held={};
            button.update(false,gripDown,fireDown,wall);
        }
        if (held.id.valid() && pickup.waiting && button.fire) {
            // Preserve the aim and charge of a click during the brief handoff.
            pickup.queued=true;
            pickup.launch=view.launch(button.chargeMs);
        }
        if (held.id.valid() && !pickup.waiting && button.pull && !button.fire &&
            motion.stalled(now,held.at,view.anchor(held.car(),held.standOff()))) {
            const bool keepSeeking=held.kind==Kind::object && !button.charging && !fireDown;
            blocked.remember(held,now);
            zpefm::log("ZPEFM | blocked %s %016llx, continue %d",held.label(),held.key,keepSeeking);
            release(held,ped);
            // A stuck prop is a miss. Keep searching while right is held,
            // but never transfer a charge or an interrupted shot.
            if (!keepSeeking) button.update(false,gripDown,fireDown,wall);
            sound("DROP");
        }
        const bool click=button.fire || (button.pull && !previouslyPulling);
        const auto turn=view.aim-sampledAim,move=view.eye-sampledEye;
        const bool shifted=dot(turn,turn)>.008f*.008f || dot(move,move)>.10f*.10f;
        const bool probe=click || !lastProbe || now-lastProbe>=(shifted ? 28u : button.pull ? 45u : 80u);
        if (!wide && !held.id.valid() && probe) {
            lastProbe=now;
            sampledEye=view.eye;
            sampledAim=view.aim;
            auto h=gravityRay(ped,view);
            if (click && h.status!=2) h=gravityRay(ped,view);
            preview=gravityTarget(ped,view,h,click,gravityRay,&blocked,now,previouslyPulling && button.pull);
            if (click && !preview.id.valid()) {
                const bool body=h.status==2 && h.hit[0] && exists(h.id);
                zpefm::log("ZPEFM | no target, status %u hit %d model %016llx at %.1f m",h.status,
                           h.hit[0]!=0,body ? model(h.id) : 0ull,
                           h.status==2 && h.hit[0] ? length(h.point-view.player) : 0.f);
            }
#ifdef ZPEFM_TEST
            fixture.report(view,ped,h,preview.id,button.pull,button.fire);
#endif
            if (preview.id.valid() && (button.pull || button.fire)) {
                held=preview;
                preview={};
                pickup={};
                pickup.began=now;
                motion={held.at,now};
#ifdef ZPEFM_COMBINED
                pickup.tethered=melee::tethered(held.id,held.key);
#endif
                if (!held.activate(pickup.tethered)) {
                    pickup.fromSeat=true;
                    pickup.seatOrigin=held.at;
                    pickup.waiting=true;
                    pickup.directShot=pickup.queued=button.fire;
                    if (button.fire) pickup.launch=view.launch(button.chargeMs);
                }
                zpefm::log("ZPEFM | grab %s %llx at %.1f m%s",held.label(),held.key,
                           length(held.at-view.player),pickup.tethered ? " tethered" : "");
                if (!button.fire && !rampStarted) sound("GRAB");
            }
        }
#ifdef ZPEFM_COMBINED
        // A direct shot also has a target here. Use that same handle for
        // the cable crossing test instead of casting a second, shorter ray.
        share(Phase::equipped);
#endif
        flights.advance(ped,view,now,held.id);
        if (held.id.valid() && !pickup.waiting) {
#ifdef ZPEFM_TEST
            fixture.report(view,ped,{},held.id,gripDown,button.fire);
#endif
            if (button.fire || (pickup.queued && (gripDown || pickup.directShot))) {
                held.resume();
                const auto velocity=pickup.queued ? pickup.launch : view.launch(button.chargeMs,held.car());
                flights.launch(held,velocity,now);
                sound("LAUNCH");
                lastShot=now;
                zpefm::log("ZPEFM | launch at %.1f m, %u ms, %.1f m/s",
                           length(held.at-view.player),button.chargeMs,length(velocity));
                held={};
            } else if (!button.pull) {
                release(held,ped);
                sound("DROP");
                logLine("ZPEFM | drop");
            } else {
                held.carry(view,MISC::GET_FRAME_TIME(),!pickup.freeCarry,pickup.rise(held.at),
                           pickup.tethered ? now-pickup.began : View::liftMs);
            }
        }
        wave.tick(ped,view,held.id,flights,now);
        // Play the ramp once. A successful throw or drop replaces it directly.
        if (!button.charging) {
            if (chargePlaying) stopSound();
            rampStarted=false;
        } else if (!rampStarted && wall-button.started>=holdDelayMs) {
            sound("CHARGE",true);
            rampStarted=true;
        }
        const unsigned shotAge=lastShot ? now-lastShot : UINT_MAX;
        gesture.update(ped,view,button.pull || (wide && button.charging),held.id.valid(),now,shotAge);
        if (wide) pulse::sight(wave.live,button.charging,wall-button.started);
        else reticle(preview.id.valid(),held.id.valid(),shotAge);
    }
}
}
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason==DLL_PROCESS_ATTACH) {
        pluginModule=module;
        unloadHandlerRegister(module,beforeReload);
#ifdef ZPEFM_COMBINED
        // The full cable viewport also covers the gravity sight and wheel.
        melee::initialize(module);
#else
        scriptRegister(module,keepOverlay);
#endif
        scriptRegister(module,run);
        keyboardHandlerRegister(onKey);
    } else if (reason==DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(module);
    }
    return TRUE;
}
