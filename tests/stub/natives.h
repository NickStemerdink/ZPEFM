#pragma once
// Minimal host doubles for the plugin. Entity and Vector3 use the actual SDK layout.
#include <types.h>
#include <cassert>
#include <climits>
#include <cmath>
#include <string>

using DWORD=uint32_t;
using WORD=uint16_t;
using BYTE=uint8_t;
using HMODULE=void*;
using LPVOID=void*;
#define APIENTRY
enum { DLL_PROCESS_ATTACH=1, DLL_PROCESS_DETACH=0, VK_LBUTTON=1, VK_RBUTTON=2,
       VK_XBUTTON2=6, VK_GAMEPAD_RIGHT_SHOULDER=0xC7,
       VK_TAB=9, VK_GAMEPAD_LEFT_SHOULDER=0xC8, VK_ESCAPE=27, VK_F3=114, VK_F4=115, VK_F10=121, VK_GAMEPAD_MENU=0xCF };

namespace sim {
constexpr Entity player{1,1}, body{2,2}, trailer{4,4}, patrolDriver{5,5}, follower{6,6};
constexpr Hash fists=0x5595784F, pistol=0x63701876, bat=0x29E48687, knuckles=0xE9578D10;
constexpr Vector3 eye{20,26,5}, origin{20,30,4};
struct World {
    unsigned ms=0, writes=0, activations=0;
    unsigned poses=0, bounds=0, steps=0;
    bool obstruction=false, ragdoll=false, suspended=false;
    unsigned knockouts=0;
    bool present=true, dead=false, cuffed=false;
    Hash selected=knuckles, carriedWeapon=0;
    bool armAllowed=true;
    unsigned draws=0, blockedActions=0, frozenTime=0;
    unsigned grants=0, restores=0, grantFrames=0;
    bool owned=true, grantFails=false, delayDraw=false, icon=true, tile=false, title=false;
    bool modeBlocked=false;
    bool weaponKnown=true, rightBlocked=false, inCar=false;
    bool ped=false, animal=false, secondary=false, otherPlayer=false, rider=false;
    bool scenario=false, entering=false, entryFlag=false, seatAttachment=false;
    unsigned scenarioExits=0;
    Vehicle ride{}, playerRide{}, allowedPatrol{};
    uint64_t driverKey=0;
    bool car=false, attached=false, mission=false, focus=true, staticProp=false;
    bool staticPhysics=false, broken=false, fragile=false;
    unsigned castStatus=2;
    bool cablesEnabled=false, focusedTile=true, madTitle=false, clearBlocked=false;
    bool directTools=false;
    bool mouseCaptured=false, mouseAvailable=true;
    uint32_t buttons=0;
    int32_t scroll=0;
    bool aimTrailer=false, trailerExists=false, trailerIsPerson=false;
    Vector3 trailerPosition{20,42,5}, trailerVelocity{};
    unsigned trailerWrites=0, cablesDrawn=0;
    float frameTime=.02f;
    bool followerExists=false,followerUpright=false,bodyDead=false;
    Vector3 followerPosition{20,46,5}, followerVelocity{};
    unsigned followerWrites=0;
    bool los=true, ray=true, aimed=false, wall=false, firingBlocked=false, mouseBlocked=false;
    bool wheel=false, reticle=false, cyan=false, amber=false;
    uint64_t key=0xABCDEF1234567890ull;
    Vector3 pos{20,50,5}, velocity{}, angles{}, probeEnd{};
    Vector3 hand{}, waistOffset{};
    std::string hud, cue;
};
inline World world;
}

void scriptWait(DWORD);
inline void (*waitHandler)(DWORD)=scriptWait;
#define WAIT(ms) waitHandler(ms)
inline void (*registeredScripts[2])(){};
inline void scriptRegister(HMODULE module,void(*handler)()) {
    assert(module==&sim::world && handler && !registeredScripts[1]);
    registeredScripts[registeredScripts[0] ? 1 : 0]=handler;
}
inline void scriptUnregister(HMODULE module) {
    assert(module==&sim::world);
    registeredScripts[0]=registeredScripts[1]=nullptr;
}
inline void (*reloadHandler)()=nullptr;
inline void unloadHandlerRegister(HMODULE module,void(*handler)()) {
    assert(module==&sim::world && !reloadHandler);
    reloadHandler=handler;
}
using Handler=void(*)(DWORD,WORD,BYTE,BOOL,BOOL,BOOL,BOOL);
inline Handler registeredKeys=nullptr;
inline void keyboardHandlerRegister(Handler handler) {
    assert(handler && !registeredKeys);
    registeredKeys=handler;
}
inline void keyboardHandlerUnregister(Handler handler) {
    assert(handler==registeredKeys);
    registeredKeys=nullptr;
}
inline unsigned getGameVersion() { return 1794606036; }
inline bool gameStoryKnown() { return true; }
inline DWORD GetTickCount() { return sim::world.ms; }
inline DWORD GetCurrentProcessId() { return 42; }
inline int GetForegroundWindow() { return sim::world.focus ? 42 : 99; }
inline void GetWindowThreadProcessId(int window, DWORD* pid) { *pid=window; }
inline void logLine(const char*) {}
inline BOOL giveWeapon(Ped ped,Hash id) {
    auto& w=sim::world;
    assert(ped==sim::player && id==sim::knuckles && !w.wheel && !w.owned);
    ++w.grants;
    if (w.grantFails) return FALSE;
    for (unsigned i=0;i<w.grantFrames;++i) scriptWait(0);
    w.owned=w.icon=true;
    if (!w.delayDraw) w.selected=id;
    return TRUE;
}
inline bool zpefmWheelIcon() { return sim::world.icon; }
inline bool zpefmWheelFocused() { return sim::world.focusedTile; }
constexpr uint32_t VH_BLOCK_MOUSE=4;
inline void blockGameInput(uint32_t what) {
    assert(what==VH_BLOCK_MOUSE && sim::world.focus && !sim::world.inCar);
    assert(!sim::world.wheel || (sim::world.buttons & 3));
    sim::world.mouseCaptured=true;
}
struct VhMouse { uint32_t size,buttons; int32_t wheel; };
inline BOOL getMouseState(VhMouse* mouse) {
    assert(mouse && mouse->size==sizeof(*mouse));
    mouse->buttons=sim::world.buttons;
    mouse->wheel=sim::world.scroll;
    return sim::world.focus && sim::world.mouseAvailable;
}
inline void blockGameKey(int key) {
    if (key=='R') { sim::world.clearBlocked=true; return; }
    if (key=='1') { sim::world.modeBlocked=true; return; }
    assert(key==VK_LBUTTON || key==VK_RBUTTON);
    if (key==VK_LBUTTON) sim::world.mouseBlocked=true;
    if (key==VK_RBUTTON) sim::world.rightBlocked=true;
}
inline bool inMeleeTile(float x,float y) {
    assert(sim::world.wheel);
#ifndef ZPEFM_COMBINED
    assert(sim::world.icon);
#endif
    if (x>=.32f && x<=.44f && y>=.57f && y<=.71f) return true;
    assert(x>=.43f && x<=.57f && y>=.44f && y<=.50f);
    return false;
}
inline void drawRect(float x,float y,float width,float height,unsigned rgba) {
    if ((rgba & 255)<=1) {
        // The wheel and the sight share a single fixed Wine drawing surface.
        assert(width<.001f && height<.001f);
        if (x==.328f && y==.421f) sim::world.bounds|=1;
        if (x==.559f && y==.696f) sim::world.bounds|=2;
        return;
    }
    if (sim::world.wheel) {
        assert(inMeleeTile(x,y)==inMeleeTile(x+width,y+height));
    }
    else assert(x>.45f && x+width<.55f && y>.42f && y+height<.58f);
}
inline void drawLine(float x,float y,float x2,float y2,float,unsigned rgba) {
    if (sim::world.wheel) {
        const bool tile=inMeleeTile(x,y);
        assert(tile==inMeleeTile(x2,y2));
        if (tile) sim::world.tile=true;
        else {
            sim::world.title=true;
            if (rgba==0xFF9973FF) sim::world.madTitle=true;
        }
        return;
    }
    if (sim::world.cablesEnabled) {
        assert(x>.264f && x<.736f && y>.264f && y<.736f);
        assert(x2>.264f && x2<.736f && y2>.264f && y2<.736f);
        if ((rgba>>8)==0xFF987A) ++sim::world.cablesDrawn;
        if ((rgba>>8)==0x151224) sim::world.reticle=true;
        if (rgba==0xFFC162FF) sim::world.amber=true;
        return;
    }
    assert(std::abs(x-.5f)<.05f && std::abs(y-.5f)<.08f);
    assert(std::abs(x2-.5f)<.05f && std::abs(y2-.5f)<.08f);
    sim::world.reticle=true;
    if (rgba==0x62F1F4FF) sim::world.cyan=true;
    if (rgba==0xFFC162FF) sim::world.amber=true;
}
inline void drawText(const char* label,float x,float y,float,unsigned,int) {
    inMeleeTile(x,y);
    sim::world.hud=label;
    assert(sim::world.hud=="ZPEFM");
}
namespace vh {
template<class T> T invoke(uint64_t,Entity id) {
    return id==sim::patrolDriver ? sim::world.driverKey : sim::world.key;
}
}
namespace CAM {
inline BOOL IS_SCREEN_FADED_IN() { return TRUE; }
inline Vector3 GET_FINAL_RENDERED_CAM_COORD() { return sim::eye; }
inline Vector3 GET_FINAL_RENDERED_CAM_ROT(int) { return sim::world.angles; }
inline Vector3 GET_GAMEPLAY_CAM_COORD() { return sim::eye; }
inline Vector3 GET_GAMEPLAY_CAM_ROT(int) { return sim::world.angles; }
}
namespace GRAPHICS {
inline BOOL GET_SCREEN_COORD_FROM_WORLD_COORD(Vector3 at, Any x, Any y) {
    *reinterpret_cast<float*>(x)=.5f+(at.x-sim::eye.x)*.008f;
    *reinterpret_cast<float*>(y)=.5f;
    return TRUE;
}
}
namespace MISC {
inline int GET_GAME_TIMER() { return sim::world.frozenTime ? sim::world.frozenTime : sim::world.ms; }
inline float GET_FRAME_TIME() { return sim::world.frameTime; }
}
namespace VEHICLE {
inline bool siren=false;
inline Ped GET_DRIVER_OF_VEHICLE(Entity) { return sim::world.driverKey ? sim::patrolDriver : Ped{}; }
inline BOOL IS_VEHICLE_SIREN_ON(Entity) { return siren; }
}
namespace PAD {
inline void DISABLE_CONTROL_ACTION(int group,Hash action,BOOL disable) {
    assert(group==0 && disable && sim::world.firingBlocked && sim::world.focus && !sim::world.inCar);
    constexpr Hash expected[]={
        0x07CE1E61,0x0283C582,0xF84FA74F,0x406ADFAE,0xB2F377E8,0xB5EEEFB7,0x215BD5F2,
        0x72C288E6,0x2277FAE9,0xADEAF48C,0xEF3A81B7,0x0522B243,0xA2CADE62,0x0AF99998
    };
    for (unsigned i=0;i<14;++i) {
        if (action!=expected[i]) continue;
        sim::world.blockedActions|=1u<<i;
        return;
    }
    assert(false);
}
}
namespace PLAYER {
inline int wanted=0;
inline int GET_PLAYER_WANTED_LEVEL(Entity) { return wanted; }
inline Ped PLAYER_PED_ID() { return sim::world.present ? sim::player : Ped{}; }
inline Ped VI_GET_SECONDARY_PLAYER_PED() { return sim::world.secondary ? sim::body : Ped{}; }
inline int GET_PLAYER_INDEX() { return 0; }
inline void DISABLE_PLAYER_FIRING(Any,BOOL block) { sim::world.firingBlocked=block; }
inline BOOL GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(int,Any id) {
    if (sim::world.aimed) *reinterpret_cast<Entity*>(id)=sim::body;
    return sim::world.aimed;
}
}
namespace PED {
inline void SET_PED_CAN_ARM_IK(Ped id,BOOL active) { assert(id==sim::player && active); }
inline int GET_PED_BONE_INDEX(Entity id,int key) {
    if ((id==sim::follower && sim::world.followerExists) ||
        (id==sim::trailer && sim::world.trailerIsPerson)) return -1;
    if (id==sim::body && sim::world.ped && static_cast<unsigned>(key)==0x8133DE19u) return 7;
    assert(id==sim::player);
    return 42;
}
inline void SET_IK_TARGET(Entity id,int arm,Entity,int,Vector3 at,int,int,int) {
    assert(arm==4);
    assert(id==sim::player);
    if (sim::world.directTools) assert(sim::world.firingBlocked && sim::world.mouseBlocked);
    else assert(sim::world.weaponKnown && sim::world.selected==sim::knuckles);
    assert(sim::world.focus && !sim::world.inCar);
    assert(std::isfinite(at.x) && std::isfinite(at.y) && std::isfinite(at.z));
    sim::world.hand=at;
    ++sim::world.poses;
}
inline BOOL IS_PED_HUMAN(Ped id) { return id==sim::player || !sim::world.animal; }
inline BOOL IS_PED_A_PLAYER(Ped id) { return id==sim::player || sim::world.otherPlayer; }
inline BOOL IS_PED_ON_FOOT(Ped id) { return id==sim::player ? !sim::world.inCar : !sim::world.rider; }
inline Vehicle GET_VEHICLE_PED_IS_USING(Ped id,BOOL last) {
    assert(!last);
    auto active=id==sim::player ? sim::world.playerRide : sim::world.ride;
    return active.valid() ? active : IS_PED_ON_FOOT(id) ? Vehicle{} : Vehicle{3,3};
}
inline BOOL IS_PED_IN_ANY_VEHICLE(Ped id,BOOL,BOOL,BOOL) { return !IS_PED_ON_FOOT(id); }
inline BOOL IS_PED_GETTING_INTO_A_VEHICLE(Ped id) { return id==sim::body && (sim::world.entering || sim::world.entryFlag); }
inline Vehicle GET_VEHICLE_PED_IS_ENTERING(Ped id,BOOL) {
    return id==sim::body && sim::world.entering ? sim::trailer : Vehicle{};
}
inline BOOL IS_PED_USING_ANY_SCENARIO(Ped id,BOOL) { return id==sim::body && sim::world.scenario; }
inline void SET_PED_SHOULD_PLAY_IMMEDIATE_SCENARIO_EXIT(Ped id) {
    assert(id==sim::body && sim::world.ped && sim::world.scenario &&
           (!sim::world.attached || sim::world.seatAttachment) && !sim::world.rider);
    ++sim::world.scenarioExits;
}
inline BOOL IS_PED_RAGDOLL(Ped id) {
    return (id==sim::body && sim::world.ragdoll) ||
           (id==sim::follower && sim::world.followerExists && !sim::world.followerUpright) ||
           (id==sim::trailer && sim::world.trailerIsPerson);
}
}
namespace WEAPON {
inline BOOL HAS_PED_GOT_WEAPON(Ped ped,Hash id,int slot,BOOL) {
    assert(ped==sim::player && id==sim::knuckles && slot==0);
    return sim::world.owned;
}
inline BOOL IS_PED_CARRYING_WEAPON(Ped ped,Hash id) {
    assert(ped==sim::player);
    const auto& w=sim::world;
    if (id==sim::knuckles) return w.owned && w.icon;
    return id && id!=sim::fists && ((w.weaponKnown && id==w.selected) || id==w.carriedWeapon);
}
inline BOOL IS_PED_ARMED(Ped ped,int mask) {
    assert(ped==sim::player && mask==7);
    const auto& w=sim::world;
    return w.armAllowed && w.weaponKnown && w.selected && w.selected!=sim::fists;
}
inline Hash GET_BEST_PED_WEAPON(Ped ped,BOOL,BOOL) {
    assert(ped==sim::player);
    return sim::world.carriedWeapon;
}
inline void SET_CURRENT_PED_WEAPON(Ped ped,Hash id,BOOL draw,int slot,BOOL,BOOL,int) {
#ifdef ZPEFM_COMBINED
    assert(draw && slot==0 && (id==sim::fists || IS_PED_CARRYING_WEAPON(ped,id)));
    if (id==sim::fists || id==sim::pistol) ++sim::world.restores;
    else ++sim::world.draws;
    if (sim::world.delayDraw) return;
#else
    assert(ped==sim::player && id!=sim::knuckles && draw && slot==0);
    ++sim::world.restores;
#endif
    sim::world.selected=id;
}
inline BOOL GET_CURRENT_PED_WEAPON(Ped ped,Any out,int slot,BOOL) {
    assert(ped==sim::player && out && slot==0);
    // The engine can fill the output even when the draw is incomplete.
    *reinterpret_cast<Hash*>(out)=sim::world.selected;
    return sim::world.weaponKnown;
}
}
namespace TASK {
inline void CLEAR_PED_TASKS(Ped id,BOOL,BOOL) {
    assert(id==sim::body && sim::world.scenario && sim::world.seatAttachment && !sim::world.mission);
}
inline void TASK_KNOCKED_OUT(Entity id,int duration,BOOL) {
    assert(id==sim::body && sim::world.ped && duration==1200);
    ++sim::world.knockouts;
}
inline BOOL IS_PED_CUFFED(Ped ped) { return ped==sim::player && sim::world.cuffed; }
}
namespace ENTITY {
using namespace sim;
inline BOOL DOES_ENTITY_EXIST(Entity id) {
    return id==player || id==body || (id==trailer && world.trailerExists) ||
           (id==patrolDriver && world.driverKey) || (id==follower && world.followerExists);
}
inline BOOL IS_ENTITY_DEAD(Entity id) { return (id==player && world.dead) || (id==body && world.bodyDead); }
inline BOOL IS_ENTITY_A_VEHICLE(Entity id) {
    return (id==body && world.car) || (id==trailer && world.trailerExists && !world.trailerIsPerson);
}
inline BOOL IS_ENTITY_A_PED(Entity id) {
    return id==player || (id==body && world.ped) || (id==patrolDriver && world.driverKey) ||
           (id==follower && world.followerExists) || (id==trailer && world.trailerIsPerson);
}
inline BOOL IS_ENTITY_AN_OBJECT(Entity id) { return id==body && !world.car && !world.ped; }
inline void SET_ENTITY_DYNAMIC(Entity id,BOOL) { assert(id==body); }
inline void FREEZE_ENTITY_POSITION(Entity id,BOOL freeze) {
    assert(id==body);
    if (world.ped || (world.fragile && (freeze || world.suspended))) {
        assert(world.suspended!=bool(freeze));
        world.suspended=freeze;
    } else assert(!freeze);
}
inline BOOL IS_ENTITY_ATTACHED(Entity) { return world.attached; }
inline BOOL IS_ENTITY_ATTACHED_TO_ANY_PED(Entity) { return world.attached && !world.seatAttachment; }
inline BOOL IS_ENTITY_ATTACHED_TO_ANY_VEHICLE(Entity) { return world.rider; }
inline BOOL IS_ENTITY_A_MISSION_ENTITY(Entity) { return world.mission; }
inline BOOL IS_ENTITY_STATIC(Entity) { return world.staticProp; }
inline BOOL DOES_ENTITY_HAVE_PHYSICS(Entity) { return !world.staticProp || world.staticPhysics; }
inline BOOL HAS_ENTITY_CLEAR_LOS_TO_ENTITY(Entity,Entity,BOOL,BOOL) { return world.los; }
inline Vector3 GET_ENTITY_COORDS(Entity id,BOOL) {
    if (id==follower) return world.followerPosition;
    return id==player ? origin : id==trailer ? world.trailerPosition : world.pos;
}
inline Vector3 GET_ENTITY_FORWARD_VECTOR(Entity) { return {0,1,0}; }
inline Vector3 GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(Entity id,Vector3 offset) {
    const auto at=GET_ENTITY_COORDS(id,FALSE);
    return {at.x+offset.x,at.y+offset.y,at.z+offset.z};
}
inline Vector3 GET_WORLD_POSITION_OF_ENTITY_BONE(Entity id,int index) {
    if (id==body && index==7) return GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(id,world.waistOffset);
    return GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(id,{.3f,.6f,.35f});
}
inline void SET_ENTITY_COORDS_NO_OFFSET(Entity id,Vector3 position,BOOL,BOOL,BOOL,float) {
    if (id==follower) {
        assert(world.followerExists && world.followerUpright && !world.attached &&
               !world.mission && !world.obstruction);
        ++world.steps;
        world.followerPosition=position;
        return;
    }
    assert(id==body && (world.ped || (world.fragile && world.suspended)) &&
           !world.attached && !world.mission && !world.obstruction);
    ++world.steps;
    world.pos=position;
}
inline float GET_ENTITY_SPEED(Entity id) {
    auto v=id==follower ? world.followerVelocity : id==trailer ? world.trailerVelocity : world.velocity;
    return std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);
}
inline void SET_ENTITY_VELOCITY(Entity id, Vector3 velocity) {
    if (id==follower) {
        assert(world.followerExists && !world.attached && !world.mission);
        world.followerVelocity=velocity;
        ++world.followerWrites;
        return;
    }
    if (id==trailer) {
        assert(world.trailerExists && !world.attached && (!world.mission || id==world.allowedPatrol));
        world.trailerVelocity=velocity;
        ++world.trailerWrites;
        return;
    }
    assert(id==body && !world.attached && (!world.mission || (world.car && id==world.allowedPatrol)));
    world.velocity=velocity;
    ++world.writes;
}
}
namespace OBJECT {
inline BOOL HAS_OBJECT_BEEN_BROKEN(Entity id,BOOL) {
    assert(ENTITY::IS_ENTITY_AN_OBJECT(id));
    return sim::world.broken;
}
}
namespace PHYSICS {
inline void ACTIVATE_PHYSICS(Entity id) {
    assert(id==sim::body || (id==sim::trailer && sim::world.trailerExists) ||
           (id==sim::follower && sim::world.followerExists));
    ++sim::world.activations;
}
}
namespace SHAPETEST {
inline int START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(Vector3,Vector3 end,int,Entity ignore,int) {
    if (ignore==sim::body || ignore==sim::follower) return 2;
    sim::world.probeEnd=end;
    return 1;
}
inline Hash GET_SHAPE_TEST_RESULT(int probe,Any hit,Any pos,Any,Any id,BOOL) {
    if (probe==2) {
        *reinterpret_cast<uint64_t*>(hit)=sim::world.obstruction;
    } else if (sim::world.wall) {
        *reinterpret_cast<uint64_t*>(hit)=1;
        *reinterpret_cast<Vector3*>(pos)={20,34,5};
    } else if (sim::world.ray) {
        *reinterpret_cast<uint64_t*>(hit)=1;
        *reinterpret_cast<Vector3*>(pos)=sim::world.aimTrailer ? sim::world.trailerPosition : sim::world.pos;
        *reinterpret_cast<Entity*>(id)=sim::world.aimTrailer ? sim::trailer : sim::body;
    }
    return sim::world.castStatus;
}
}

enum { VK_MBUTTON=4, VH_WORLD_PEDS=0, VH_WORLD_VEHICLES=1, VH_WORLD_OBJECTS=2 };
namespace sim {
inline int queries[3]{};
inline bool overflow=false, unavailable=false;
inline void resetPulse() {
    queries[0]=queries[1]=queries[2]=0;
    overflow=unavailable=false;
}
}
inline int worldGetAll(int kind,Entity* ids,int cap) {
    using namespace sim;
    assert(cap>=3 && ids && kind>=0 && kind<=2);
    ++queries[kind];
    if (unavailable) return -1;
    int n=0;
    if (kind==VH_WORLD_PEDS) ids[n++]=player;
    if (kind==VH_WORLD_VEHICLES && world.trailerExists) ids[n++]=trailer;
    if (kind==(world.ped ? VH_WORLD_PEDS : world.car ? VH_WORLD_VEHICLES : VH_WORLD_OBJECTS)) {
        ids[n++]=body;
        ids[n++]=body;
    }
    if (!overflow) return n;
    while (n<cap) ids[n++]={};
    return cap+172;
}
namespace CLOCK {
inline int hour=12,minute=0;
inline int GET_CLOCK_HOURS() { return hour; }
inline int GET_CLOCK_MINUTES() { return minute; }
}
