#pragma once
#include "target.hpp"
namespace zpefm {
struct Fixture {
    bool vehicle=false, object=false, person=false, bench=false;

    // Sample only the last Page Up actor. Keep observing it after the shot,
    // even if the player changes weapons or points the camera elsewhere.
    struct NpcProbe {
        Entity id{};
        uint64_t key=0;
        Vector3 start{};
        DWORD began=0, sampled=0, released=0;
        bool holding=false, seen=false, fired=false;

        void sample(DWORD now, const char* phase) {
            if (!exists(id) || !ENTITY::IS_ENTITY_A_PED(id) || model(id)!=key) {
                log("ZPEFM | npc unavailable after %lu ms",now-began);
                id={};
                return;
            }
            const auto p=ENTITY::GET_ENTITY_COORDS(id,FALSE);
            const auto delta=p-start;
            log("ZPEFM | npc %s +%lu ms hp %d dead %d ragdoll %d moved %.2f m delta %.2f %.2f %.2f speed %.1f",
                phase,now-began,ENTITY::GET_ENTITY_HEALTH(id),ENTITY::IS_ENTITY_DEAD(id),
                PED::IS_PED_RAGDOLL(id),length(delta),delta.x,delta.y,delta.z,ENTITY::GET_ENTITY_SPEED(id));
            sampled=now;
        }
        void begin(Ped actor) {
            id=actor;
            key=model(id);
            start=ENTITY::GET_ENTITY_COORDS(id,FALSE);
            began=GetTickCount();
            sample(began,"spawn");
        }
        void tick(DWORD now) {
            if (!id.valid()) return;
            if (holding && !seen) {
                holding=false;
                released=now;
                sample(now,"interrupted");
            }
            seen=false;
            fired=false;
            const auto age=now-released;
            const DWORD interval=holding ? 120u : !released ? 1000u : age<1000 ? 50u : 300u;
            if (now-sampled>=interval && (holding || !released || age<8000))
                sample(now,holding ? "hold" : released ? "after" : "waiting");
        }
        void observe(DWORD now, Entity selected, bool grip, bool fire) {
            // A direct push reports the preview and the held target in one tick.
            if (!id.valid() || selected!=id || fired) return;
            if (!holding && (grip || fire)) {
                sample(now,"before");
                if (!id.valid()) return;
                holding=true;
            }
            if (!holding) return;
            seen=true;
            if (!grip || fire) {
                holding=false;
                fired=fire;
                released=now;
                sample(now,fire ? "launch" : "drop");
            }
        }
    } npc;

    void press(DWORD k) {
        if (k==VK_HOME) vehicle=true;
        if (k==VK_END) object=true;
        if (k==VK_PRIOR) person=true;
        if (k==VK_NEXT) bench=true;
    }
    void weapon(Ped ped, Hash weapon, bool ready, bool wheel) {
        static DWORD snapshot=0;
        const auto ms=GetTickCount();
        npc.tick(ms);
        if (ms-snapshot>600) {
            snapshot=ms;
            const auto v=camera(ped);
            log("ZPEFM | direction %.3f %.3f %.3f aim %d",v.aim.x,v.aim.y,v.aim.z,
                PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX()));
        }
        static Hash before=1, last=1;
        static bool wasReady=false, wasWheel=false;
        alignas(16) Hash hash[4]{};
        const bool ok=WEAPON::GET_CURRENT_PED_WEAPON(ped,reinterpret_cast<Any>(hash),0,FALSE);
        if (weapon!=before || hash[0]!=last || ready!=wasReady || wheel!=wasWheel) {
            log("ZPEFM | wheel %d current %08x/%d slot %08x/%d armed %d",wheel,weapon,ready,hash[0],ok,
                WEAPON::IS_PED_ARMED(ped,7));
            before=weapon;
            last=hash[0];
            wasReady=ready;
            wasWheel=wheel;
        }
    }
    Entity body{};
    DWORD previous=0;
    bool spawn(const View& v) {
        if (!vehicle && !object && !person && !bench) return false;
        auto at=v.eye+v.aim*(v.depth(v.player)+(vehicle ? 10.f : 7.f));
        at.z=v.player.z+(vehicle ? 1.f : .1f);
        body={};
        npc={};
        if (vehicle) spawnVehicle(0x4892BE1F9E76DE37ull,at,std::atan2(-v.aim.x,v.aim.y)+1.57f,&body);
        else if (person) {
            if (spawnPed(0x05FE32FB3876D61Dull,at,0.f,&body) && exists(body) && ENTITY::IS_ENTITY_A_PED(body)) {
                TASK::TASK_STAND_STILL(body,20000);
                npc.begin(body);
            }
        } else spawnObject(bench ? 0x2E4D1C24759002ACull : 0xCD3A8E666AC10D1Cull,at,&body);
        fixtureBody=body;
        vehicle=object=person=bench=false;
        log("ZPEFM | fixture spawn %d",int(exists(body)));
        return true;
    }
    void report(const View& v, Ped ped, const Hit& h, Entity selected, bool grip, bool fire) {
        const auto now=GetTickCount();
        npc.observe(now,selected,grip,fire);
        if (!fire && now-previous<(grip ? 320u : 1700u)) return;
        previous=now;
        alignas(16) float x[4]{},y[4]{};
        GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(v.eye+v.aim*10.f,reinterpret_cast<Any>(x),reinterpret_cast<Any>(y));
        auto r=CAM::GET_FINAL_RENDERED_CAM_ROT(2);
        log("ZPEFM | view %.1f %.1f %.1f | eye %.1f %.1f %.1f | rot %.3f %.3f %.3f | projected %.3f %.3f | RMB %d LMB %d armed %d nativeAim %d",
            v.player.x,v.player.y,v.player.z,v.eye.x,v.eye.y,v.eye.z,r.x,r.y,r.z,x[0],y[0],grip,fire,WEAPON::IS_PED_ARMED(ped,7),PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX()));
        const auto id=exists(h.id) ? h.id : Entity{};
        log("ZPEFM | cast %u hit %llu at %.1f %.1f %.1f | model %llx vehicle %d object %d mission %d selected %d",
            h.status,h.hit[0],h.point.x,h.point.y,h.point.z,id.valid()?model(id):0,
            id.valid() && ENTITY::IS_ENTITY_A_VEHICLE(id),id.valid() && ENTITY::IS_ENTITY_AN_OBJECT(id),
            id.valid() && ENTITY::IS_ENTITY_A_MISSION_ENTITY(id),selected.valid());
        if (exists(body)) {
            auto p=ENTITY::GET_ENTITY_COORDS(body,FALSE);
            GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(p,reinterpret_cast<Any>(x),reinterpret_cast<Any>(y));
            log("ZPEFM | fixture %.1f %.1f %.1f | gap %.2f speed %.1f miss %.1f screen %.3f %.3f | ray %d chosen %d type %d/%d mission %d static %d phys %d los %d",
                p.x,p.y,p.z,length(p-v.player),ENTITY::GET_ENTITY_SPEED(body),v.miss(p),x[0],y[0],id==body,selected==body,
                ENTITY::IS_ENTITY_A_VEHICLE(body),ENTITY::IS_ENTITY_AN_OBJECT(body),ENTITY::IS_ENTITY_A_MISSION_ENTITY(body),
                ENTITY::IS_ENTITY_STATIC(body),ENTITY::DOES_ENTITY_HAVE_PHYSICS(body),ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(ped,body,TRUE,FALSE));
        }
    }
};
}
