#pragma once
#include "physics.hpp"
#include <natives.h>
#include <array>
#include <cstdio>

namespace zpefm {

template <typename... Args>
void log(const char* fmt, Args... args) {
    char text[512];
    std::snprintf(text,sizeof(text),fmt,args...);
    logLine(text);
}

inline bool exists(Entity e) { return e.valid() && ENTITY::DOES_ENTITY_EXIST(e); }
inline View camera(Ped ped) {
    const auto at=ENTITY::GET_ENTITY_COORDS(ped,FALSE);
    auto angles=CAM::GET_FINAL_RENDERED_CAM_ROT(2);
    View view{at,CAM::GET_FINAL_RENDERED_CAM_COORD(),View::direction(angles)};
    if (!view.valid()) {
        angles=CAM::GET_GAMEPLAY_CAM_ROT(2);
        view={at,CAM::GET_GAMEPLAY_CAM_COORD(),View::direction(angles)};
    }
    // The SDK expects radians. Check the projected aim point before accepting
    // a degree conversion from a camera returning angles outside that range.
    if (view.valid() && (std::abs(angles.z)>6.29f || std::abs(angles.x)>1.58f)) {
        auto degrees=View::direction(angles*.01745329252f);
        alignas(16) float x[4]{},y[4]{};
        if (GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(view.eye+degrees*10.f,
              reinterpret_cast<Any>(x),reinterpret_cast<Any>(y)) &&
            std::abs(x[0]-.5f)<.03f && std::abs(y[0]-.5f)<.03f) view.aim=degrees;
    }
    return view;
}

#ifdef ZPEFM_TEST
inline Entity fixtureBody{};
#endif

inline uint64_t model(Entity e) {
    // The generated GET_ENTITY_MODEL wrapper truncates this build's 64-bit keys.
    return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull,e);
}
enum class Kind { object, vehicle, person, animal };

struct Hit {
    alignas(16) uint64_t hit[2]{};
    alignas(16) Vector3 point{}, normal{};
    alignas(16) Entity id{};
    unsigned status=0;
};
inline Hit trace(Entity ignore, Vector3 start, Vector3 end) {
    Hit h;
    int cast=SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(
        start,end,-1,ignore,7);
    if (cast) h.status=SHAPETEST::GET_SHAPE_TEST_RESULT(cast,reinterpret_cast<Any>(h.hit),
        reinterpret_cast<Any>(&h.point),reinterpret_cast<Any>(&h.normal),reinterpret_cast<Any>(&h.id),FALSE);
    return h;
}

struct Target {
    Entity id{};
    uint64_t key=0;
    Kind kind=Kind::object;
    Vector3 at{};
    bool suspended=false;

    bool car() const { return kind==Kind::vehicle; }
    bool actor() const { return kind==Kind::person || kind==Kind::animal; }
    const char* label() const {
        switch (kind) {
            case Kind::person: return "PERSON";
            case Kind::animal: return "ANIMAL";
            case Kind::vehicle: return "VEHICLE";
            default: return "OBJECT";
        }
    }
    void activate() const {
        // Keep living actors conscious. Only loose props need unfreezing.
        if (kind==Kind::object) {
            ENTITY::FREEZE_ENTITY_POSITION(id,FALSE);
            ENTITY::SET_ENTITY_DYNAMIC(id,TRUE);
        }
        PHYSICS::ACTIVATE_PHYSICS(id);
    }
    bool upright() const {
        return actor() && !ENTITY::IS_ENTITY_DEAD(id) && !PED::IS_PED_RAGDOLL(id);
    }
    bool step(Vector3 offset) const {
        const float distance=length(offset);
        if (distance<.001f) return true;
        const auto h=trace(id,at,at+offset*(1.f+.30f/distance));
        if (h.status!=2 || h.hit[0] || !inWorld(at+offset)) return false;
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(id,at+offset,FALSE,FALSE,FALSE,0.f);
        return true;
    }
    void resume() {
        if (!suspended) return;
        suspended=false;
        if (exists(id) && ENTITY::IS_ENTITY_A_PED(id) && model(id)==key)
            ENTITY::FREEZE_ENTITY_POSITION(id,FALSE);
    }
    void carry(const View& view, float dt) {
        if (!upright()) {
            resume();
            ENTITY::SET_ENTITY_VELOCITY(id,view.pull(at,car(),dt,actor()));
            return;
        }
        // Suspend walking while carrying a conscious actor. At rest avoid
        // reapplying a transform for every small camera or animation sway.
        if (!suspended) {
            ENTITY::SET_ENTITY_VELOCITY(id,{});
            ENTITY::FREEZE_ENTITY_POSITION(id,TRUE);
            suspended=true;
        }
        if (length(view.anchor(false)-at)<.045f) return;
        const float frame=std::isfinite(dt) ? std::clamp(dt,.004f,.04f) : .016f;
        auto velocity=view.pull(at,false,frame,true);
        velocity.z-=4.9f*frame;
        step(velocity*frame);
    }
    bool valid(Ped ped) const {
        if (!exists(id) || id==ped || key!=model(id) || ENTITY::IS_ENTITY_ATTACHED(id)) return false;
        if (actor()) {
            if (!ENTITY::IS_ENTITY_A_PED(id) || PED::IS_PED_A_PLAYER(id) ||
                id==PLAYER::VI_GET_SECONDARY_PLAYER_PED() ||
                PED::GET_VEHICLE_PED_IS_USING(id,FALSE).valid() ||
                PED::IS_PED_GETTING_INTO_A_VEHICLE(id)) return false;
        } else if (car() ? !ENTITY::IS_ENTITY_A_VEHICLE(id) : !ENTITY::IS_ENTITY_AN_OBJECT(id)) {
            return false;
        }
#ifdef ZPEFM_TEST
        if (id==fixtureBody) return true;
#endif
        return !ENTITY::IS_ENTITY_A_MISSION_ENTITY(id);
    }
    bool sample(Ped ped, const View& view) {
        if (!valid(ped)) return false;
        at=ENTITY::GET_ENTITY_COORDS(id,FALSE);
        return inWorld(at) && length(at-view.player)<range+4.f;
    }
};

// Some fixed props have physics, just like movable props at rest. Ignore
// only those that resisted a pull, until they move or the cooldown expires.
struct BlockedProp {
    struct Entry {
        Entity id{};
        uint64_t key=0;
        Vector3 at{};
        unsigned since=0;
    };
    // At most four 550 ms stalls can finish within two seconds.
    std::array<Entry,4> recent{};
    unsigned next=0;

    void remember(const Target& t, unsigned now) {
        if (t.kind!=Kind::object || !t.id.valid()) return;
        recent[next]={t.id,t.key,t.at,now};
        next=(next+1)%recent.size();
    }

    Target filter(const Target& t, unsigned now) {
        for (auto& entry : recent) {
            if (!entry.id.valid()) continue;
            if (now-entry.since>=2000u) {
                entry={};
                continue;
            }
            if (entry.id!=t.id) continue;
            if (t.kind==Kind::object && entry.key==t.key && length(t.at-entry.at)<=.18f)
                return {};
            entry={};
        }
        return t;
    }
};

// Walking AI absorbs an ordinary velocity change. For a gentle toss, follow
// a short arc until gravity takes over. A hard shot hands off to the native
// ragdoll first, then supplies a single impulse as soon as physics is ready.
struct Throw {
    Target actor{};
    Vector3 origin{}, velocity{};
    unsigned start=0;
    bool hard=false;

    void launch(const Target& target, Vector3 speed, unsigned now) {
        *this={};
        if (!target.upright()) {
            ENTITY::SET_ENTITY_VELOCITY(target.id,speed);
            return;
        }
        actor=target;
        origin=actor.at;
        start=now;
        velocity=speed;
        hard=length(speed)>=12.f;
        if (hard) TASK::TASK_KNOCKED_OUT(actor.id,1200,FALSE);
        else ENTITY::SET_ENTITY_VELOCITY(actor.id,speed);
    }

    void update(Ped ped, const View& view, unsigned now) {
        if (!actor.id.valid()) return;
        const unsigned age=now-start;
        if (age>500 || !actor.sample(ped,view)) {
            actor={};
            return;
        }
        if (hard) {
            if (age<150 && actor.upright()) return;
            ENTITY::SET_ENTITY_VELOCITY(actor.id,velocity);
            actor={};
            return;
        }
        if (!actor.upright()) {
            actor={};
            return;
        }
        const float t=std::min(age,360u)*.001f;
        auto delta=origin+velocity*t-actor.at;
        delta.z+=t*(1.6f-4.9f*t);
        if (length(delta)>.75f || !actor.step(delta) || age>=360) actor={};
    }
};

inline Hit ray(Ped ped, const View& view) {
    return trace(ped,view.eye,view.eye+view.aim*(range+view.depth(view.player)));
}

inline Target candidate(Entity id, Ped ped, const View& view) {
    if (!exists(id) || id==ped) return {};
    Kind kind=Kind::object;
    if (ENTITY::IS_ENTITY_A_VEHICLE(id)) kind=Kind::vehicle;
    else if (ENTITY::IS_ENTITY_A_PED(id)) kind=PED::IS_PED_HUMAN(id) ? Kind::person : Kind::animal;
    Target t{id,model(id),kind};
    if (!t.sample(ped,view) || length(t.at-view.player)>range || view.depth(t.at)<.6f) return {};
    if (t.kind==Kind::object && ENTITY::IS_ENTITY_STATIC(id) && !ENTITY::DOES_ENTITY_HAVE_PHYSICS(id)) return {};
    return t;
}

inline Target acquire(Ped ped, const View& view, const Hit& hit) {
    // Pending or invalid probes cannot establish a clear path for aim assist.
    if (hit.status!=2) return {};
    if (hit.hit[0] && exists(hit.id)) return candidate(hit.id,ped,view);
    const float maxDepth=range+view.depth(view.player);
    const float limit=hit.hit[0] ? std::min(view.depth(hit.point)+.6f,maxDepth) : maxDepth;
    // Use the game's aim target if the ray missed the entity. A wall, range or
    // the camera looking elsewhere takes priority over an aim assist lock.
    alignas(16) Entity aimed{};
    if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(),reinterpret_cast<Any>(&aimed))) {
        auto t=candidate(aimed,ped,view);
        if (t.id.valid() && view.miss(t.at)<(t.car() ? 1.65f : .8f) && view.depth(t.at)<limit &&
            ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(ped,aimed,TRUE,FALSE)) return t;
    }
    // A miss must not scan nearby traffic. That query can fault after a throw,
    // even during an idle reticle refresh with both mouse buttons released.
    return {};
}
}
