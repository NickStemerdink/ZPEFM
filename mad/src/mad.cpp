#define NOMINMAX
#include "version.h"
#include "network.hpp"
#include "aim.hpp"
#include "wheel.hpp"
#include "gesture.hpp"
#include <mmsystem.h>
#include "rebound_audio.hpp"
#include "reaction.hpp"
#include <climits>

namespace zpefm::mad {
using melee::Phase;
using melee::Frame;
HMODULE module=nullptr;
ReboundAudio reboundAudio{};
bool clearKey=false, clearing=false, linked=false, played=false;
#ifndef ZPEFM_COMBINED
bool shortcut=false;
constexpr Hash zpefmWeapon=0xE9578D10;
bool grip=false, attack=false, tab=false, shoulder=false, items=false, cancel=false;
unsigned selectionSerial=0;

#ifdef MAD_TEST
void contactKey(DWORD k);
#endif

void keyEvent(DWORD k,WORD,BYTE,BOOL,BOOL alt,BOOL repeated,BOOL up) {
    if (k==VK_RBUTTON) grip=!up && !alt;
    if (k==VK_LBUTTON) attack=!up && !alt;
    if (k==VK_TAB) tab=!up && !alt;
    if (k==VK_GAMEPAD_LEFT_SHOULDER) shoulder=!up;
    // Paired play skips the solo loop. Close the item page on wheel release
    // here too, so Z can switch back to ZPEFM on the next visit.
    if (!tab && !shoulder) items=false;
    if (k=='R') clearKey=!up && !alt;
    if (alt || repeated || up) return;
#ifdef MAD_TEST
    contactKey(k);
#endif
    if (k==VK_ESCAPE || k==VK_F10 || k==VK_GAMEPAD_MENU) cancel=true;
    if (k==VK_TAB || k==VK_GAMEPAD_LEFT_SHOULDER) ++selectionSerial;
    if (tab || shoulder) {
        if (k=='Q' || k==VK_GAMEPAD_RIGHT_SHOULDER || k==VK_XBUTTON2) items=!items;
        if (k=='Z' && !items) shortcut=true;
    }
}

#endif

void cue(const char* name) {
    played=PlaySoundA(name,module,SND_RESOURCE|SND_ASYNC|SND_NODEFAULT);
    if (!played) log("MAD | sound unavailable %s",name);
}

// The arm solver blends towards the request. Its target can be well away
// from the animated hand while turning or carrying a band behind the back.
struct Lead {
    Span span{};
    unsigned nextStation=0;
    int handIndex=-1;

    static Vector3 gripPoint(Vector3 player,Vector3 goal,Vector3 hand) {
        const auto reach=length(hand-player);
        if (!inWorld(hand) || !(reach>.18f && reach<1.4f) || length(hand-goal)>1.15f)
            return goal;
        return hand;
    }

    void hold(const Frame& f,const View& view,const End& pin) {
        const auto first=pin.point();
        const auto delta=first-view.player;
        const auto toward=delta*(1.f/std::max(1.f,length(delta)));
        const auto goal=ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
            f.player,{.34f,.44f,.42f+.18f*view.aim.z})+toward*.18f;
        if (!inWorld(goal) || length(goal-view.player)>1.4f) return;
        constexpr int rightArm=4;
        PED::SET_PED_CAN_ARM_IK(f.player,TRUE);
        PED::SET_IK_TARGET(f.player,rightArm,{},-1,goal,0,105,140);
        if (handIndex==-1) {
            // skel_r_finger20 is the base of the right middle finger.
            // Resolve once per grip, since indices depend on the skeleton.
            constexpr int rightKnuckle=0x20103C31;
            const int index=PED::GET_PED_BONE_INDEX(f.player,rightKnuckle);
            handIndex=index>0 && index<2048 ? index : -2;
        }
        const auto grip=handIndex>0 ? gripPoint(view.player,goal,
            ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(f.player,handIndex)) : goal;
        span.update(project(first),project(grip),first,grip,view,-.85f,false,f.now);
        // Keep the loose strand narrow enough to see the closed fist.
        span.radius=gripRadius;
        span.fittingB=false;
        if (!span.visible()) return;
        const auto sun=daylight();
        if (batch.begin(view,depthSubmit()) && batch.add(span,sun,false,true,false)) return;
        for (int i=0;i<2;++i)
            span.checkOcclusion(f.player,view,station(nextStation++),pin.body.id);
        drawCable(span,0.f,PlayerMask{view},sun,false,true);
    }
};

struct Device {
    Network net{};
    Reactions reactions{};
    unsigned lastTwang=0;
    bool sounded=false;

    void soundRebound(unsigned wall) {
        // A cluster of catches should sound like one hard hit. Leave
        // walking traffic quiet and keep the gravity gun's audio playing.
        if (net.strike<9.f || (sounded && wall-lastTwang<125)) return;
        reboundAudio.play(module,net.strike>=45.f);
        lastTwang=wall;
        sounded=true;
    }

    End pin{}, preview{};
    Gesture hand{};
    Lead lead{};
    Aim aim{};
    unsigned unavailable=0, lost=0;
    bool pending=false;

    // A transient attachment or vehicle transition may last just one frame.
    // Wait for this exact actor to become eligible again. Do not select or
    // apply forces to a replacement, a player or any protected target.
    bool track(const Frame& f,const View& view) {
        if (!pin.valid() || pin.sample(f.player,view.player)) {
            pending=false;
            return true;
        }
        const auto& body=pin.body;
        const bool same=exists(body.id) && body.id!=f.player && model(body.id)==body.key;
        const bool sameKind=same && (body.actor() ? ENTITY::IS_ENTITY_A_PED(body.id) &&
            !PED::IS_PED_A_PLAYER(body.id) && body.id!=PLAYER::VI_GET_SECONDARY_PLAYER_PED() :
            body.car() ? ENTITY::IS_ENTITY_A_VEHICLE(body.id) : ENTITY::IS_ENTITY_AN_OBJECT(body.id));
        if (sameKind && !body.valid(f.player)) {
            if (!pending) {
                pending=true;
                unavailable=f.wall;
                log("MAD | pin unavailable %s attached %d mission %d riding %d entering %d",
                    body.label(),ENTITY::IS_ENTITY_ATTACHED(body.id),ENTITY::IS_ENTITY_A_MISSION_ENTITY(body.id),
                    body.actor() && PED::GET_VEHICLE_PED_IS_USING(body.id,FALSE).valid(),
                    body.actor() && PED::IS_PED_GETTING_INTO_A_VEHICLE(body.id));
            }
            if (f.wall-unavailable<350) return false;
        }
        log("MAD | point lost %s, same entity %d",pin.label(),same);
        pin={};
        pending=false;
        aim={};
        lost=f.wall;
        lastLink=0;
        net.stopReel();
        return false;
    }
    unsigned lastProbe=0, lastLink=0, rejected=0, pressed=0;
    bool chosen=false;
    bool active=false, right=false, left=false, clear=false;

#ifndef ZPEFM_COMBINED
    bool wheelOpen=false, draft=false, confirm=false;
    bool selection() const { return wheelOpen && confirm ? draft : chosen; }
#endif

    void holster() {
        active=false;
        pin=preview={};
        hand={};
        lead={};
        aim={};
        pending=false;
        lost=0;
        lastLink=lastProbe=rejected=0;
        net.stopReel();
    }

    bool tick(const Frame& f,bool paired) {
        DepthTick depthTick;
        // A bystander can still be falling when the player clears the cables.
        if (f.phase!=Phase::reset) net.trips.settle(f);
        const auto phase=f.phase;
        const bool detach=f.grip && !right, attach=f.attack && !left, reset=clearKey && !clear;
        reactions.tick(f,[&](const Target& body) {
            if (!active || reset || pending) return false;
            const End target{body};
            for (const auto& node : net.nodes) if (node.end.same(target))
                return !node.drag.pulled || f.now-node.drag.pulledAt>1500;
            return pin.valid() && pin.same(target);
        });
#ifndef ZPEFM_COMBINED
        const bool release=left && !f.attack;
        const bool viaKey=shortcut;
        shortcut=false;
#endif
        right=f.grip;
        left=f.attack;
        clear=clearKey;
        if (!clear) clearing=false;
        if (clearing) blockGameKey('R'); // A held cut must not become a wheel drop.
        if (phase==Phase::reset || phase==Phase::paused) {
            net.walker={};
            if (phase==Phase::reset) { net={}; sounded=false; }
            holster();
#ifndef ZPEFM_COMBINED
            wheelOpen=confirm=false;
#endif
            return false;
        }
        const bool wheel=phase==Phase::wheel || phase==Phase::items;
        if (wheel) {
            holster();
#ifndef ZPEFM_COMBINED
            if (!wheelOpen) draft=chosen;
            wheelOpen=true;
            const auto tile=phase==Phase::items ? WheelTile{} : meleeTile();
            // The wheel's native selection is unchanged while the player is
            // hovering. Only cycle on a fresh press over the knuckles icon.
            if (paired && phase==Phase::wheel &&
                ((tile.focused && (attach || detach || viaKey)) || (!tile.shown && viaKey))) {
                draft=!draft;
                logLine(draft ? "MAD | wheel MAD" : "MAD | wheel ZPEFM");
            }
            confirm=phase==Phase::wheel && (tile.focused || !tile.shown);
            wheelHint(tile,paired ? draft : true,paired);
#endif
            net.update(f,false);
            return true;
        }
#ifndef ZPEFM_COMBINED
        if (wheelOpen) {
            // The native weapon can take several frames to finish drawing.
            // Remember the chosen mode but never use it on a different item.
            if (paired) chosen=selection();
            wheelOpen=confirm=false;
        }
#endif
        if (phase!=Phase::equipped || (paired && !chosen)) {
            holster();
            Entity direct{};
#ifndef ZPEFM_COMBINED
            // Separate modules can only see the last frame's grip.
            if (paired && phase==Phase::equipped && release && !f.held.valid() && !net.links.empty()) {
                const auto view=camera(f.player);
                if (view.valid()) direct=acquire(f.player,view,ray(f.player,view)).id;
            }
#endif
            net.update(f,true,nullptr,false,direct);
            soundRebound(f.wall);
            return false;
        }
        blockGameKey('R');
#ifndef ZPEFM_COMBINED
        blockGameKey(VK_LBUTTON);
        blockGameKey(VK_RBUTTON);
        PLAYER::DISABLE_PLAYER_FIRING(PLAYER::GET_PLAYER_INDEX(),TRUE);
#endif
        const auto view=camera(f.player);
        if (!view.valid()) { holster(); return true; }
        if (!active) {
            active=true;
            logLine("MAD | selected");
        }
        const bool usable=track(f,view);
        if (!lastProbe || attach || detach || f.now-lastProbe>=50 || aim.shifted(view)) {
            preview=net.snapAnchor(aim.update(f.player,view,f.now,attach || detach));
            lastProbe=f.now;
        }
        if (reset) {
            clearing=true;
            net={};
            pin={};
            aim={};
            pending=false;
            lastLink=rejected=lost=0;
            cue("CUT");
            logLine("MAD | cleared");
        } else if (detach) {
            net.stopReel();
            if (aim.depthLimit<=0.f) rejected=f.wall;
        } else if (!usable) {
            if (!pending) cue("CUT");
            net.stopReel();
        } else if (attach) {
            pressed=f.wall;
            lost=0;
            net.stopReel();
            if (!preview.valid() || (pin.valid() && pin.same(preview))) {
                // A hold on the current end or in the air resumes the winch
                // without creating another link or changing the chain.
                if (preview.valid() || aim.clearMiss) net.armReel(pin);
                if (!preview.valid() && !net.reelArmed) rejected=f.wall;
            } else if (!pin.valid()) {
                pin=preview;
                lastLink=rejected=0;
                cue("PIN");
                reactions.pin(pin.body,f);
                log("MAD | pin %s",pin.fixed ? "ANCHOR" : pin.body.label());
            } else if (net.connect(pin,preview,f.now)) {
                pin=preview;
                net.armReel();
                lastLink=f.wall;
                rejected=0;
                cue("LINK");
                reactions.pin(pin.body,f);
            } else rejected=f.wall;
        }
        if (!left) net.stopReel();
        net.reeling=net.reelArmed && f.wall-pressed>=180;
        // Aim assistance can suggest a nearby car for the left button.
        // Cutting must use the centre ray or the cable under the sight.
        const bool removed=net.update(f,true,&aim.center,detach && !reset,{},&pin,&view,aim.depthLimit);
        soundRebound(f.wall);
        if (detach && !reset && aim.depthLimit>0.f) {
            if (removed || pin.valid()) cue("CUT");
            if (removed) log("MAD | cut, %zu remaining",net.links.size());
            else if (pin.valid()) logLine("MAD | chain ended");
            pin={};
            aim={};
            pending=false;
            lastLink=rejected=lost=0;
        }
        const bool pinned=pin.valid() && usable;
        if (pinned && lastLink && !net.attached(pin)) {
            // The other end broke away. The next click still continues
            // from this point, so return the free cable to the hand.
            lastLink=0;
            cue("CUT");
        }
        const bool valid=pinned ? net.accepts(pin,preview) : preview.valid();
        const bool holding=pinned && !lastLink && !net.reeling;
        if (holding) lead.hold(f,view,pin);
        else lead={};
        // Snap the hand forward as the clasp locks, then let locomotion
        // take over. Only the winch keeps an arm raised after that.
        const unsigned shotAge=pinned && lastLink ? f.wall-lastLink : UINT_MAX;
        hand.update(f.player,view,false,net.reeling,f.wall,shotAge);
        const bool invalid=(rejected && f.wall-rejected<400 && !net.reeling)
                        || (lost && f.wall-lost<600);
        const auto color=invalid ? missed : pending || net.reeling ? locked :
            net.canCut ? cutting : valid ? (preview.fixed ? fixed : movable) :
            pinned ? locked : neutral;
        sight(color);
        return true;
    }
};

Device device;
#ifdef MAD_TEST
#include "contact_fixture.hpp"
#endif

void unload() {
    batch.count=0;
    batch.finish(depthSubmit());
    device={};
    reboundAudio.stop();
    if (played) PlaySoundA(nullptr,nullptr,0);
    played=linked=clearing=clearKey=false;
#ifndef ZPEFM_COMBINED
    shortcut=false;
#endif
}

#if defined(_WIN32) && !defined(ZPEFM_COMBINED)
// In solo mode the device grants and watches the knuckles itself. When both
// ASIs are present, ZPEFM is the sole inventory owner and dispatches each tick.
bool focused() {
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    return pid==GetCurrentProcessId();
}
bool onFoot(Ped player) {
    return exists(player) && CAM::IS_SCREEN_FADED_IN() && !ENTITY::IS_ENTITY_DEAD(player)
        && !TASK::IS_PED_CUFFED(player) && PED::IS_PED_ON_FOOT(player)
        && !PED::GET_VEHICLE_PED_IS_USING(player,FALSE).valid()
        && !PED::IS_PED_GETTING_INTO_A_VEHICLE(player) && !PED::IS_PED_RAGDOLL(player);
}
#include "loadout.hpp"

void runSolo() {
    if (getGameVersion()!=1794606036u || !gameStoryKnown()) {
        logLine("MAD | unsupported build");
        for (;;) WAIT(1000);
    }
    logLine("MAD | loaded " MAD_VERSION);
    const auto began=GetTickCount();
    bool warned=false;
    Ped owner{};
    Loadout inventory;
    DWORD stable=0,last=0;
    unsigned previous=0;
    for (;;) {
        WAIT(0);
        if (linked) { WAIT(1000); continue; }
        const auto wall=GetTickCount();
        if (GetModuleHandleW(L"ZPEFM.asi")) {
            if (!warned && wall-began>5000) {
                logLine("MAD | waiting for ZPEFM 1.2.3 or later. Disable older ZPEFM versions to use MAD alone.");
                warned=true;
            }
            continue;
        }
        const auto now=static_cast<unsigned>(MISC::GET_GAME_TIMER());
        const auto player=PLAYER::PLAYER_PED_ID();
        const bool paused=cancel || !focused() || !last || wall-last>450 || now==previous;
        cancel=false;
        previous=now;
        last=wall;
        const bool wheel=tab || shoulder;
        if (!wheel) items=false;
        Phase phase=Phase::paused;
        if (owner!=player || !exists(player) || ENTITY::IS_ENTITY_DEAD(player) || TASK::IS_PED_CUFFED(player)) {
            owner=player;
            inventory={};
            stable=0;
            phase=Phase::reset;
        } else if (paused || !onFoot(player)) {
            stable=inventory.restore=0;
            if (!paused && CAM::IS_SCREEN_FADED_IN()) phase=Phase::holstered;
        } else {
            if (!stable) stable=wall;
            if (wall-stable>=300) {
                if (wheel) {
                    inventory.restore=0;
                    phase=items ? Phase::items : Phase::wheel;
                } else {
                    alignas(16) Hash hash[4]{};
                    const auto current=WEAPON::GET_CURRENT_PED_WEAPON(player,reinterpret_cast<Any>(hash),0,TRUE) ? hash[0] : 0;
                    if (!inventory.pending(player,current,wall,wall-stable))
                        phase=current==zpefmWeapon ? Phase::equipped : Phase::holstered;
                }
            }
        }
        device.tick({player,{},now,wall,phase,grip,attack},false);
    }
}
#endif
}

#ifdef ZPEFM_COMBINED
void melee::initialize(HMODULE instance) {
    zpefm::mad::module=instance;
    scriptRegister(instance,zpefm::mad::keepCableSurface);
}

void melee::shutdown() {
    zpefm::mad::unload();
}

void melee::control(DWORD key,bool down) {
    if (key=='R') zpefm::mad::clearKey=down;
}

bool melee::showWheel(bool cable) {
    return zpefm::mad::toolWheel(cable);
}

void melee::chooseTool(Tool tool) {
    zpefm::mad::device.chosen=tool==Tool::cable;
}

bool melee::cableSelected() {
    return zpefm::mad::device.chosen;
}

static zpefm::mad::Node* tetheredNode(Entity id,uint64_t key) {
    for (auto& node : zpefm::mad::device.net.nodes)
        if (!node.end.fixed && node.end.body.id==id && node.end.body.key==key) return &node;
    return nullptr;
}

bool melee::tethered(Entity id,uint64_t key) {
    return tetheredNode(id,key)!=nullptr;
}

void melee::launchFall(Entity id,uint64_t key,uint32_t now) {
    // Keep a taut line from moving an upright target during the handoff.
    if (auto* node=tetheredNode(id,key)) node->drag.launchFall(now);
}

BOOL melee::dispatch(const Frame* frame) {
#else
#ifdef _WIN32
extern "C" __declspec(dllexport)
#endif
BOOL MadFrameV1(const melee::Frame* frame) {
#endif
    using namespace zpefm::mad;
    if (!linked) {
        linked=true;
        logLine("MAD | ready, sharing controls with ZPEFM");
    }
#ifdef MAD_TEST
    checkContacts(*frame);
    const bool consumed=device.tick(*frame,true);
    if (contactFixture.walking && frame->phase!=melee::Phase::paused)
        contactFixture.sample(*frame);
    return consumed;
#else
    return device.tick(*frame,true);
#endif
}

#if defined(_WIN32) && !defined(ZPEFM_COMBINED)
BOOL APIENTRY DllMain(HMODULE instance,DWORD reason,LPVOID) {
    using namespace zpefm::mad;
    if (reason==DLL_PROCESS_ATTACH) {
        module=instance;
        unloadHandlerRegister(instance,unload);
        scriptRegister(instance,keepCableSurface);
        scriptRegister(instance,runSolo);
        keyboardHandlerRegister(keyEvent);
    } else if (reason==DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(keyEvent);
        scriptUnregister(instance);
    }
    return TRUE;
}
#endif
