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
#include "wheel.hpp"

namespace {
using namespace zpefm;
constexpr Hash zpefmWeapon=0xE9578D10; // Brass Knuckles, a separate native melee entry
#ifdef ZPEFM_TEST
Fixture fixture;
#endif
bool items=false;
unsigned selectionSerial=0;
HMODULE pluginModule=nullptr;
bool cueStarted=false, chargePlaying=false;
Target held;
bool grip=false, attack=false, tab=false, shoulder=false, cancel=false;
void onKey(DWORD k, WORD, BYTE, BOOL, BOOL alt, BOOL repeated, BOOL up) {
    if (k==VK_RBUTTON) grip=!up && !alt;
    if (k==VK_LBUTTON) attack=!up && !alt;
    if (k==VK_TAB) tab=!up && !alt;
    if (k==VK_GAMEPAD_LEFT_SHOULDER) shoulder=!up;
    if (alt || repeated || up) return;
    if (k==VK_TAB || k==VK_GAMEPAD_LEFT_SHOULDER) ++selectionSerial;
    if ((tab || shoulder) && (k=='Q' || k==VK_GAMEPAD_RIGHT_SHOULDER || k==VK_XBUTTON2)) items=!items;
    if (k==VK_ESCAPE || k==VK_F10 || k==VK_GAMEPAD_MENU) cancel=true;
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

Hash selected(Ped ped) {
    alignas(16) Hash weapon[4]{};
    const bool ready=WEAPON::GET_CURRENT_PED_WEAPON(ped,reinterpret_cast<Any>(weapon),0,TRUE);
#ifdef ZPEFM_TEST
    fixture.weapon(ped,weapon[0],ready,tab || shoulder);
#endif
    return ready ? weapon[0] : 0;
}

#include "loadout.hpp"

void release(Target& held, Ped ped) {
    held.resume();
    if (exists(ped) && held.valid(ped)) ENTITY::SET_ENTITY_VELOCITY(held.id,{});
    held={};
}

void beforeReload() {
    if (held.id.valid()) release(held,PLAYER::PLAYER_PED_ID());
    stopSound();
}

// Each actor may need several frames before physics accepts the impulse.
// Keep pending throws independent of new input, with no heap on the script fiber.
struct Flights {
    Throw pending[16]{};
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
        if (next.actor.id.valid()) ++count;
    }
};

void run() {
    if (getGameVersion()!=1794606036u || !gameStoryKnown()) {
        logLine("ZPEFM | unsupported build");
        for (;;) WAIT(1000);
    }
    logLine("ZPEFM | loaded " ZPEFM_VERSION);
    bool active=false;
    Loadout loadout;
    Gesture gesture;
    Target preview;
    held={};
    Motion motion;
    BlockedProp blocked;
    Flights flights;
    Trigger button;
    bool rampStarted=false;
    DWORD stable=0, lastTick=0;
    unsigned lastProbe=0, lastShot=0, previous=0;
    Ped owner{};
    for (;;) {
        WAIT(0);
        const auto wall=GetTickCount();
        const auto now=static_cast<unsigned>(MISC::GET_GAME_TIMER());
        const bool interrupt=cancel || !focused() || !lastTick || wall-lastTick>450 || now==previous;
        lastTick=wall;
        previous=now;
        cancel=false;
        const bool wheel=tab || shoulder;
        if (!wheel) items=false;
        const auto ped=PLAYER::PLAYER_PED_ID();
        const bool changed=owner!=ped;
        const auto disengage=[&] {
            if (changed) held.resume();
            else if (held.id.valid()) release(held,ped);
            if (chargePlaying) stopSound();
            rampStarted=false;
            if (active) logLine("ZPEFM | holstered");
            held=preview={};
            active=false;
            gesture={};
            lastShot=0;
            button.update(false,grip,attack,wall);
        };
        if (changed) {
            loadout={};
            blocked={};
        }
        if (changed || interrupt || !onFoot(ped)) {
            flights.count=0;
            loadout.restore=0;
            disengage();
            stable=0;
            owner=ped;
            continue;
        }
        if (!stable) stable=wall;
        if (wall-stable<300) {
            button.update(false,grip,attack,wall);
            continue;
        }
        const Hash current=selected(ped);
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
            loadout.restore=0;
            disengage();
            if (!items) wheelHint();
            continue;
        }
        if (loadout.pending(ped,current,wall,wall-stable) || current!=zpefmWeapon) {
            finishShots();
            lastTick=GetTickCount(); // Inventory grants may yield for several frames.
            disengage();
            continue;
        }
        if (!active) {
            active=true;
            logLine("ZPEFM | selected");
        }
        // Keep raw mouse transitions in ViceHook but do not engage the game's
        // aim lock or trigger. Camera, movement, wheel and keyboard stay live.
        blockGameKey(VK_RBUTTON);
        blockGameKey(VK_LBUTTON);
        PLAYER::DISABLE_PLAYER_FIRING(PLAYER::GET_PLAYER_INDEX(),TRUE);
        const View view=camera(ped);
        if (!view.valid()) {
            flights.count=0;
            disengage();
            continue;
        }
#ifdef ZPEFM_TEST
        if (PED::IS_PED_SHOOTING(ped)) logLine("ZPEFM | ordinary shot detected");
        if (fixture.spawn(view)) continue;
#endif
        const bool previouslyPulling=button.pull;
        button.update(true,grip,attack,wall);
        if (held.id.valid() && !held.sample(ped,view)) {
            held.resume();
            held={};
            button.update(false,grip,attack,wall);
            logLine("ZPEFM | lost");
        }
        if (held.id.valid() && button.pull && !button.fire &&
            motion.stalled(now,held.at,view.anchor(held.car()))) {
            blocked.remember(held,now);
            release(held,ped);
            button.update(false,grip,attack,wall);
            sound("DROP");
            logLine("ZPEFM | blocked");
        }
        const bool probe=button.fire || (button.pull && !previouslyPulling)
                       || now-lastProbe>=(button.pull ? 55u : 110u);
        if (!held.id.valid() && probe) {
            lastProbe=now;
            const auto h=ray(ped,view);
            preview=blocked.filter(acquire(ped,view,h),now);
#ifdef ZPEFM_TEST
            fixture.report(view,ped,h,preview.id,button.pull,button.fire);
#endif
            if (preview.id.valid() && (button.pull || button.fire)) {
                held=preview;
                preview={};
                motion={held.at,now};
                held.activate();
                zpefm::log("ZPEFM | grab %s %llx at %.1f m",held.label(),held.key,length(held.at-view.player));
                if (!button.fire && !rampStarted) sound("GRAB");
            }
        }
        flights.advance(ped,view,now,held.id);
        if (held.id.valid()) {
#ifdef ZPEFM_TEST
            fixture.report(view,ped,{},held.id,grip,button.fire);
#endif
            if (button.fire) {
                held.resume();
                flights.launch(held,view.launch(button.chargeMs),now);
                sound("LAUNCH");
                lastShot=now;
                zpefm::log("ZPEFM | launch at %.1f m, %u ms, %.1f m/s",
                           length(held.at-view.player),button.chargeMs,launchSpeed(button.chargeMs));
                held={};
            } else if (!button.pull) {
                release(held,ped);
                sound("DROP");
                logLine("ZPEFM | drop");
            } else {
                held.carry(view,MISC::GET_FRAME_TIME());
            }
        }
        // Play the ramp once. A successful throw or drop replaces it directly.
        if (!button.charging) {
            if (chargePlaying) stopSound();
            rampStarted=false;
        } else if (!rampStarted && wall-button.started>=holdDelayMs) {
            sound("CHARGE",true);
            rampStarted=true;
        }
        const unsigned shotAge=lastShot ? now-lastShot : UINT_MAX;
        gesture.update(ped,view,button.pull,held.id.valid(),now,shotAge);
        reticle(preview.id.valid(),held.id.valid(),shotAge);
    }
}
}
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason==DLL_PROCESS_ATTACH) {
        pluginModule=module;
        unloadHandlerRegister(module,beforeReload);
        scriptRegister(module,keepOverlay);
        scriptRegister(module,run);
        keyboardHandlerRegister(onKey);
    } else if (reason==DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(module);
    }
    return TRUE;
}
