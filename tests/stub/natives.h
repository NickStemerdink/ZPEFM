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
       VK_TAB=9, VK_GAMEPAD_LEFT_SHOULDER=0xC8, VK_ESCAPE=27, VK_F3=114, VK_F10=121, VK_GAMEPAD_MENU=0xCF };

namespace sim {
constexpr Entity player{1,1}, body{2,2};
constexpr Hash fists=0x5595784F, pistol=0x63701876, bat=0x29E48687, knuckles=0xE9578D10;
constexpr Vector3 eye{20,26,5}, origin{20,30,4};
struct World {
    unsigned ms=0, writes=0, activations=0;
    unsigned poses=0, bounds=0, steps=0;
    bool obstruction=false, ragdoll=false, suspended=false;
    unsigned knockouts=0;
    bool present=true, dead=false, cuffed=false;
    Hash selected=knuckles;
    unsigned grants=0, restores=0, grantFrames=0;
    bool owned=true, grantFails=false, delayDraw=false, icon=true, tile=false, title=false;
    bool weaponKnown=true, rightBlocked=false, inCar=false;
    bool ped=false, animal=false, secondary=false, otherPlayer=false, rider=false;
    bool car=false, attached=false, mission=false, focus=true, staticProp=false;
    bool los=true, ray=true, aimed=false, wall=false, firingBlocked=false, mouseBlocked=false;
    bool wheel=false, reticle=false, cyan=false, amber=false;
    uint64_t key=0xABCDEF1234567890ull;
    Vector3 pos{20,50,5}, velocity{}, angles{};
    Vector3 hand{};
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
inline void scriptUnregister(HMODULE) {}
inline void (*reloadHandler)()=nullptr;
inline void unloadHandlerRegister(HMODULE module,void(*handler)()) {
    assert(module==&sim::world);
    reloadHandler=handler;
}
using Handler=void(*)(DWORD,WORD,BYTE,BOOL,BOOL,BOOL,BOOL);
inline void keyboardHandlerRegister(Handler) {}
inline void keyboardHandlerUnregister(Handler) {}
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
inline void blockGameKey(int key) {
    assert(key==VK_LBUTTON || key==VK_RBUTTON);
    if (key==VK_LBUTTON) sim::world.mouseBlocked=true;
    if (key==VK_RBUTTON) sim::world.rightBlocked=true;
}
inline bool inMeleeTile(float x,float y) {
    assert(sim::world.wheel && sim::world.icon);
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
        else sim::world.title=true;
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
template<class T> T invoke(uint64_t,Entity) { return sim::world.key; }
}
namespace CAM {
inline BOOL IS_SCREEN_FADED_IN() { return TRUE; }
inline Vector3 GET_FINAL_RENDERED_CAM_COORD() { return sim::eye; }
inline Vector3 GET_FINAL_RENDERED_CAM_ROT(int) { return sim::world.angles; }
inline Vector3 GET_GAMEPLAY_CAM_COORD() { return sim::eye; }
inline Vector3 GET_GAMEPLAY_CAM_ROT(int) { return sim::world.angles; }
}
namespace GRAPHICS {
inline BOOL GET_SCREEN_COORD_FROM_WORLD_COORD(Vector3, Any x, Any y) {
    *reinterpret_cast<float*>(x)=*reinterpret_cast<float*>(y)=.5f;
    return TRUE;
}
}
namespace MISC {
inline int GET_GAME_TIMER() { return sim::world.ms; }
inline float GET_FRAME_TIME() { return .02f; }
}
namespace PLAYER {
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
inline int GET_PED_BONE_INDEX(Entity id,int) { assert(id==sim::player); return 42; }
inline void SET_IK_TARGET(Entity id,int arm,Entity,int,Vector3 at,int,int,int) {
    assert(arm==4);
    assert(id==sim::player && sim::world.weaponKnown && sim::world.selected==sim::knuckles);
    assert(sim::world.focus && !sim::world.inCar);
    assert(std::isfinite(at.x) && std::isfinite(at.y) && std::isfinite(at.z));
    sim::world.hand=at;
    ++sim::world.poses;
}
inline BOOL IS_PED_HUMAN(Ped id) { return id==sim::player || !sim::world.animal; }
inline BOOL IS_PED_A_PLAYER(Ped id) { return id==sim::player || sim::world.otherPlayer; }
inline BOOL IS_PED_ON_FOOT(Ped id) { return id==sim::player ? !sim::world.inCar : !sim::world.rider; }
inline Vehicle GET_VEHICLE_PED_IS_USING(Ped id,BOOL) { return IS_PED_ON_FOOT(id) ? Vehicle{} : Vehicle{3,3}; }
inline BOOL IS_PED_IN_ANY_VEHICLE(Ped id,BOOL,BOOL,BOOL) { return !IS_PED_ON_FOOT(id); }
inline BOOL IS_PED_GETTING_INTO_A_VEHICLE(Ped) { return FALSE; }
inline BOOL IS_PED_RAGDOLL(Ped id) { return id==sim::body && sim::world.ragdoll; }
}
namespace WEAPON {
inline BOOL HAS_PED_GOT_WEAPON(Ped ped,Hash id,int slot,BOOL) {
    assert(ped==sim::player && id==sim::knuckles && slot==0);
    return sim::world.owned;
}
inline void SET_CURRENT_PED_WEAPON(Ped ped,Hash id,BOOL draw,int slot,BOOL,BOOL,int) {
    assert(ped==sim::player && id!=sim::knuckles && draw && slot==0);
    ++sim::world.restores;
    sim::world.selected=id;
}
inline BOOL GET_CURRENT_PED_WEAPON(Ped ped,Any out,int slot,BOOL) {
    assert(ped==sim::player && out && slot==0);
    *reinterpret_cast<Hash*>(out)=sim::world.selected;
    return sim::world.weaponKnown;
}
}
namespace TASK {
inline void TASK_KNOCKED_OUT(Entity id,int duration,BOOL) {
    assert(id==sim::body && sim::world.ped && duration==1200);
    ++sim::world.knockouts;
}
inline BOOL IS_PED_CUFFED(Ped ped) { return ped==sim::player && sim::world.cuffed; }
}
namespace ENTITY {
using namespace sim;
inline BOOL DOES_ENTITY_EXIST(Entity id) { return id==player || id==body; }
inline BOOL IS_ENTITY_DEAD(Entity id) { return id==player && world.dead; }
inline BOOL IS_ENTITY_A_VEHICLE(Entity id) { return id==body && world.car; }
inline BOOL IS_ENTITY_A_PED(Entity id) { return id==player || (id==body && world.ped); }
inline BOOL IS_ENTITY_AN_OBJECT(Entity id) { return id==body && !world.car && !world.ped; }
inline void SET_ENTITY_DYNAMIC(Entity id,BOOL) { assert(id==body); }
inline void FREEZE_ENTITY_POSITION(Entity id,BOOL freeze) {
    assert(id==body);
    if (world.ped) {
        assert(world.suspended!=bool(freeze));
        world.suspended=freeze;
    } else assert(!freeze);
}
inline BOOL IS_ENTITY_ATTACHED(Entity) { return world.attached; }
inline BOOL IS_ENTITY_A_MISSION_ENTITY(Entity) { return world.mission; }
inline BOOL IS_ENTITY_STATIC(Entity) { return world.staticProp; }
inline BOOL DOES_ENTITY_HAVE_PHYSICS(Entity) { return !world.staticProp; }
inline BOOL HAS_ENTITY_CLEAR_LOS_TO_ENTITY(Entity,Entity,BOOL,BOOL) { return world.los; }
inline Vector3 GET_ENTITY_COORDS(Entity id,BOOL) { return id==player ? origin : world.pos; }
inline Vector3 GET_ENTITY_FORWARD_VECTOR(Entity) { return {0,1,0}; }
inline Vector3 GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(Entity id,Vector3 offset) {
    const auto at=GET_ENTITY_COORDS(id,FALSE);
    return {at.x+offset.x,at.y+offset.y,at.z+offset.z};
}
inline Vector3 GET_WORLD_POSITION_OF_ENTITY_BONE(Entity id,int) {
    return GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(id,{.3f,.6f,.35f});
}
inline void SET_ENTITY_COORDS_NO_OFFSET(Entity id,Vector3 position,BOOL,BOOL,BOOL,float) {
    assert(id==body && world.ped && !world.attached && !world.mission && !world.obstruction);
    ++world.steps;
    world.pos=position;
}
inline void SET_ENTITY_VELOCITY(Entity id, Vector3 velocity) {
    assert(id==body && !world.attached && !world.mission);
    world.velocity=velocity;
    ++world.writes;
}
}
namespace PHYSICS {
inline void ACTIVATE_PHYSICS(Entity id) { assert(id==sim::body); ++sim::world.activations; }
}
namespace VEHICLE {
inline Vehicle GET_CLOSEST_VEHICLE(Vector3,float,Hash,int) { return sim::world.car ? sim::body : Entity{}; }
}
namespace SHAPETEST {
inline int START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(Vector3,Vector3,int,Entity ignore,int) { return ignore==sim::body ? 2 : 1; }
inline Hash GET_SHAPE_TEST_RESULT(int probe,Any hit,Any pos,Any,Any id,BOOL) {
    if (probe==2) {
        *reinterpret_cast<uint64_t*>(hit)=sim::world.obstruction;
    } else if (sim::world.wall) {
        *reinterpret_cast<uint64_t*>(hit)=1;
        *reinterpret_cast<Vector3*>(pos)={20,34,5};
    } else if (sim::world.ray) {
        *reinterpret_cast<uint64_t*>(hit)=1;
        *reinterpret_cast<Vector3*>(pos)=sim::world.pos;
        *reinterpret_cast<Entity*>(id)=sim::body;
    }
    return 2;
}
}
