#pragma once
#include "physics.hpp"
#include "response.hpp"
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
inline bool enteringVehicle(Ped person) {
    // Dispatch officers can raise the task flag immediately after a lift
    // while standing in the street. Require an actual entry target.
    if (!PED::IS_PED_GETTING_INTO_A_VEHICLE(person)) return false;
    const auto car=PED::GET_VEHICLE_PED_IS_ENTERING(person,FALSE);
    return exists(car) && ENTITY::IS_ENTITY_A_VEHICLE(car);
}

inline bool seatedAtProp(Ped person) {
    return PED::IS_PED_USING_ANY_SCENARIO(person,FALSE) &&
        !ENTITY::IS_ENTITY_ATTACHED_TO_ANY_PED(person) &&
        !ENTITY::IS_ENTITY_ATTACHED_TO_ANY_VEHICLE(person) &&
        !PED::IS_PED_IN_ANY_VEHICLE(person,FALSE,FALSE,FALSE);
}

inline bool playerVehicle(Ped player,Vehicle id) {
    if (PED::GET_VEHICLE_PED_IS_USING(player,FALSE)==id) return true;
    const Ped other=PLAYER::VI_GET_SECONDARY_PLAYER_PED();
    return exists(other) && PED::GET_VEHICLE_PED_IS_USING(other,FALSE)==id;
}

// The caller has hit a live ped. Current vehicle handles remain useful
// through windows even when the on-foot flag lags behind a seat change.
inline Vehicle occupiedVehicle(Ped player,Ped person) {
    if (person==player || PED::IS_PED_A_PLAYER(person) || person==PLAYER::VI_GET_SECONDARY_PLAYER_PED() ||
        enteringVehicle(person)) return {};
    const auto car=PED::GET_VEHICLE_PED_IS_USING(person,FALSE);
    return exists(car) && ENTITY::IS_ENTITY_A_VEHICLE(car) ? car : Vehicle{};
}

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
    // Permission belongs to this explicitly selected car, never a model alone.
    bool patrol=false;
    // Selection only. Clear this before applying any physics.
    bool seat=false;

    bool car() const { return kind==Kind::vehicle; }
    float standOff() const { return car() ? aircraftClearance(key) : 0.f; }
    bool inReach(const View& view,float reach) const {
        const float margin=car() ? std::max(12.f,standOff()) : 4.f;
        return inWorld(at) && length(at-view.player)<reach+margin;
    }
    bool actor() const { return kind==Kind::person || kind==Kind::animal; }
    const char* label() const {
        switch (kind) {
            case Kind::person: return "PERSON";
            case Kind::animal: return "ANIMAL";
            case Kind::vehicle: return "VEHICLE";
            default: return "OBJECT";
        }
    }
    bool activate(bool tethered=false) {
        // Keep living actors conscious. Only loose props need unfreezing.
        if (kind==Kind::object && tethered) return true; // Already awake in MAD.
        if (kind==Kind::object) {
            ENTITY::FREEZE_ENTITY_POSITION(id,FALSE);
            ENTITY::SET_ENTITY_DYNAMIC(id,TRUE);
        } else if (kind==Kind::person && upright() && PED::IS_PED_USING_ANY_SCENARIO(id,FALSE)) {
            // Only a committed grip or completed link can interrupt a seat.
            PED::SET_PED_SHOULD_PLAY_IMMEDIATE_SCENARIO_EXIT(id);
            if (seat) {
                seat=false;
                TASK::CLEAR_PED_TASKS(id,TRUE,FALSE);
                log("Seat exit requested for %016llx, attached %d",key,ENTITY::IS_ENTITY_ATTACHED(id));
                // The engine owns the seat constraint until the exit is complete.
                return false;
            }
        }
        if (seat) { seat=false; return false; }
        PHYSICS::ACTIVATE_PHYSICS(id);
        return true;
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
        if (exists(id) && model(id)==key && (actor() ? ENTITY::IS_ENTITY_A_PED(id) :
                kind==Kind::object && ENTITY::IS_ENTITY_AN_OBJECT(id)))
            ENTITY::FREEZE_ENTITY_POSITION(id,FALSE);
    }
    void carry(const View& view, float dt, bool suspend=true, float clearance=0.f,
               unsigned liftAge=View::liftMs) {
        const bool carton=kind==Kind::object && looseCarton(key);
        if (!carton && !upright()) {
            resume();
            const auto mode=actor() ? PullMode::ragdoll : PullMode::solid;
            auto velocity=view.pull(at,car(),dt,mode,standOff());
            if (kind==Kind::object) velocity=view.liftProp(at,velocity,liftAge);
            ENTITY::SET_ENTITY_VELOCITY(id,velocity);
            return;
        }
        // Suspend walking or fragile debris physics until release. Avoid
        // kicking a carton resting against another prop on the first frame.
        if (!suspended && suspend) {
            if (!carton) ENTITY::SET_ENTITY_VELOCITY(id,{});
            ENTITY::FREEZE_ENTITY_POSITION(id,TRUE);
            suspended=true;
        }
        const float frame=std::isfinite(dt) ? std::clamp(dt,.004f,.04f) : .016f;
        // Clear the armrest before pulling horizontally. The same collision
        // trace as a normal carry stops this under a low ceiling.
        if (clearance>.02f && step({0,0,std::min(clearance,5.f*frame)})) return;
        if (length(view.anchor(false)-at)<.045f) return;
        auto velocity=view.pull(at,false,frame,PullMode::guided);
        velocity.z-=4.9f*frame;
        if (carton) velocity=view.liftProp(at,velocity,liftAge);
        step(velocity*frame);
    }
    const char* rejection(Ped ped, bool* transient=nullptr) const {
        if (transient) *transient=false;
        if (!exists(id)) return "despawned";
        if (id==ped) return "player";
        if (key!=model(id)) return "replaced";
        if (actor()) {
            if (!ENTITY::IS_ENTITY_A_PED(id)) return "replaced";
            if (PED::IS_PED_A_PLAYER(id) || id==PLAYER::VI_GET_SECONDARY_PLAYER_PED()) return "player";
            if (PED::GET_VEHICLE_PED_IS_USING(id,FALSE).valid()) return "riding";
            if (enteringVehicle(id)) {
                // Only an existing grip or cable may wait for a cancelled
                // entry. New selections and actual passengers stay excluded.
                if (transient) *transient=kind==Kind::person;
                return "entering";
            }
        } else if (car()) {
            if (!ENTITY::IS_ENTITY_A_VEHICLE(id)) return "replaced";
            if (playerVehicle(ped,id)) return "player vehicle";
        } else if (!ENTITY::IS_ENTITY_AN_OBJECT(id)) return "replaced";
        else if (OBJECT::HAS_OBJECT_BEEN_BROKEN(id,FALSE)) return "broken";
        const bool attached=ENTITY::IS_ENTITY_ATTACHED(id);
        if (!attached && car() && patrol) return nullptr;
#ifdef ZPEFM_TEST
        if (!attached && id==fixtureBody) return nullptr;
#endif
        if ((!attached || (seat && kind==Kind::person && seatedAtProp(id))) &&
            !ENTITY::IS_ENTITY_A_MISSION_ENTITY(id)) return nullptr;
        if (transient) *transient=kind==Kind::person;
        return attached ? "attached" : "mission";
    }
    bool valid(Ped ped) const { return rejection(ped)==nullptr; }
    bool sample(Ped ped, const View& view, float reach=range) {
        if (!valid(ped)) return false;
        at=ENTITY::GET_ENTITY_COORDS(id,FALSE);
        return inReach(view,reach);
    }
};

// Keep an existing lock through a short state change, without ever steering
// a protected body. A replacement, player, rider or missing handle fails
// immediately. The grip and cable measure the grace period on the game clock.
struct Pickup {
    static constexpr unsigned grace=250;
    unsigned began=0;
    bool waiting=false,freeCarry=false,queued=false,directShot=false;
    bool fromSeat=false,tethered=false;
    Vector3 seatOrigin{};
    Vector3 launch{};
    float rise(Vector3 at) {
        if (!fromSeat) return 0.f;
        const auto delta=at-seatOrigin;
        if (delta.z>=1.15f || delta.x*delta.x+delta.y*delta.y>1.f) fromSeat=false;
        return fromSeat ? std::min(1.2f,1.18f-delta.z) : 0.f;
    }
    bool refresh(Target& body,Ped player,const View& view,unsigned now,bool pulling) {
        bool transient=false;
        const auto reason=body.rejection(player,&transient);
        if (reason && (!transient || (!pulling && !directShot) || (waiting && now-began>=grace))) {
            log("ZPEFM | lost %s %016llx, %s",body.label(),body.key,reason);
            return false;
        }
        body.at=ENTITY::GET_ENTITY_COORDS(body.id,FALSE);
        if (!body.inReach(view,gravityRange)) {
            log("ZPEFM | lost %s %016llx, distance %.2f",body.label(),body.key,length(body.at-view.player));
            return false;
        }
        if (reason && !waiting) {
            began=now;
            log("ZPEFM | waiting for %016llx, %s",body.key,reason);
            // Undo only our own freeze. If the actor returns to ambient
            // control, use checked position steps without freezing again.
            body.resume();
            freeCarry=true;
        }
        // Let the game finish the stand-up transition before suspending AI.
        if (!reason && waiting && fromSeat && now-began<150) return true;
        if (!reason && waiting) log("ZPEFM | resumed %016llx after %u ms",body.key,now-began);
        waiting=reason!=nullptr;
        return true;
    }
};

enum class Selector { mad, gravity };
// Only a direct hit on the vehicle or one of its occupants can opt in a
// police vehicle. Neither aim assist nor passing traffic inherits this exception.
inline Target directCar(Ped player,const View& view,const Hit& hit,bool occupant,bool click,Selector tool) {
    const auto car=hit.id;
    if (hit.status!=2 || !hit.hit[0] || !inWorld(hit.point) || !exists(car) ||
        !ENTITY::IS_ENTITY_A_VEHICLE(car)) return {};
    const auto key=model(car);
    const bool mission=ENTITY::IS_ENTITY_A_MISSION_ENTITY(car);
    const bool attached=ENTITY::IS_ENTITY_ATTACHED(car);
    const bool gravity=tool==Selector::gravity;
    const float reach=gravity ? gravityRange : range;
    const bool policeHeli=gravity && key==policeMaverick;
    const bool check=click || sharedPatrolModel(key) || policeHeli;
    const bool siren=check && VEHICLE::IS_VEHICLE_SIREN_ON(car);
    const int wanted=check ? PLAYER::GET_PLAYER_WANTED_LEVEL(player) : 0;
    const auto driver=check && !attached ? VEHICLE::GET_DRIVER_OF_VEHICLE(car) : Ped{};
    const auto driverKey=exists(driver) && ENTITY::IS_ENTITY_A_PED(driver) &&
        !PED::IS_PED_A_PLAYER(driver) ? model(driver) : 0;
    const bool uniform=patrolOfficer(driverKey) || (policeHeli && policeAircrew(driverKey));
    const auto at=ENTITY::GET_ENTITY_COORDS(car,FALSE);
    const float centreDistance=length(at-view.player),hitDistance=length(hit.point-view.player);
    Target target{};
    // Measure the bumper itself at maximum reach. Reject stale window hits
    // if the passenger and the reported vehicle are already far apart.
    const float extent=gravity && !occupant ? std::max(12.f,aircraftClearance(key)) : 12.f;
    if (!attached && inWorld(at) && view.depth(at)>=.6f && centreDistance<reach+extent &&
        view.depth(hit.point)>=.7f && hitDistance<=reach && length(hit.point-at)<=extent) {
        target={car,key,Kind::vehicle,at};
        target.patrol=policeResponse(key,siren,wanted,uniform) ||
            (policeHeli && (uniform || (siren && wanted>0)));
        if (!target.valid(player)) target={};
    }
    if (click) log("%s | vehicle click model %016llx mission %d attached %d occupant %d siren %d wanted %d patrol driver %d hit %.2f centre %.2f accepted %d",
                   gravity ? "ZPEFM" : "MAD",static_cast<unsigned long long>(key),mission,attached,occupant,siren,wanted,uniform,
                   hitDistance,centreDistance,target.id.valid());
    return target;
}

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

    Target filter(const Target& t, unsigned now,bool continuing=false) {
        for (auto& entry : recent) {
            if (!entry.id.valid()) continue;
            if (!continuing && now-entry.since>=2000u) {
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
        if (age>500 || !actor.sample(ped,view,gravityRange)) {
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

inline Hit rayTo(Ped ped, const View& view,float reach) {
    return trace(ped,view.eye,view.eye+view.aim*(reach+view.depth(view.player)));
}

inline Hit ray(Ped ped,const View& view) { return rayTo(ped,view,range); }
inline Hit gravityRay(Ped ped,const View& view) { return rayTo(ped,view,gravityRange); }

inline Target candidate(Entity id, Ped ped, const View& view, float reach=range) {
    if (!exists(id) || id==ped) return {};
    Kind kind=Kind::object;
    if (ENTITY::IS_ENTITY_A_VEHICLE(id)) kind=Kind::vehicle;
    else if (ENTITY::IS_ENTITY_A_PED(id)) kind=PED::IS_PED_HUMAN(id) ? Kind::person : Kind::animal;
    Target t{id,model(id),kind};
    if (kind==Kind::person && ENTITY::IS_ENTITY_ATTACHED(id) && seatedAtProp(id)) t.seat=true;
    if (!t.sample(ped,view,reach) || length(t.at-view.player)>reach || view.depth(t.at)<.6f) return {};
    if (t.kind==Kind::object && ENTITY::IS_ENTITY_STATIC(id) && !ENTITY::DOES_ENTITY_HAVE_PHYSICS(id)) return {};
    return t;
}

inline Target acquire(Ped ped, const View& view, const Hit& hit, float reach=range) {
    // Pending or invalid probes cannot establish a clear path for aim assist.
    if (hit.status!=2) return {};
    if (hit.hit[0] && exists(hit.id)) return candidate(hit.id,ped,view,reach);
    const float maxDepth=reach+view.depth(view.player);
    const float limit=hit.hit[0] ? std::min(view.depth(hit.point)+.6f,maxDepth) : maxDepth;
    // Use the game's aim target if the ray missed the entity. A wall, range or
    // the camera looking elsewhere takes priority over an aim assist lock.
    alignas(16) Entity aimed{};
    if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(),reinterpret_cast<Any>(&aimed))) {
        auto t=candidate(aimed,ped,view,reach);
        if (t.id.valid() && view.miss(t.at)<(t.car() ? 1.65f : .8f) && view.depth(t.at)<limit &&
            ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(ped,aimed,TRUE,FALSE)) return t;
    }
    // A miss must not scan nearby traffic. That query can fault after a throw,
    // even during an idle reticle refresh with both mouse buttons released.
    return {};
}

inline std::array<Vector3,4> sightOffsets(const View& view) {
    const float h=std::hypot(view.aim.x,view.aim.y);
    const Vector3 right=h>.001f ? Vector3{view.aim.y/h,-view.aim.x/h,0.f} : Vector3{1,0,0};
    const Vector3 up{right.y*view.aim.z,-right.x*view.aim.z,h};
    return {right*(-.012f),right*.012f,up*.012f,up*(-.012f)};
}

// A chair can be immediately behind the waist. Only relax the normal
// depth margin for an actual upper hit on a person using a scenario.
inline bool upperSeat(const View& view,const Hit& direct,const Hit& hit,const Target& target) {
    if (target.kind!=Kind::person || target.id!=hit.id) return false;
    if (direct.hit[0] && (view.depth(hit.point)+.05f>=view.depth(direct.point) ||
                          view.depth(target.at)>=view.depth(direct.point))) return false;
    return PED::IS_PED_USING_ANY_SCENARIO(target.id,FALSE);
}

// These collision bodies resisted a full pull despite reporting physics.
// Keep them as occluders and leave MAD's attachment rules unchanged.
inline bool fixedGravityProp(const Target& target) {
    return target.kind==Kind::object &&
        (target.key==0x7BCA4C8F369D4D16ull || // veg_hedge_a_5m_01
         target.key==0x1A4BCC4EAFB4238Full || // veg_hedge_a_5m_curve_01
         target.key==0x4125C2DD9857F772ull || // veg_hedge_a_3m_curve_02
         target.key==0xE9ACBD08A9AA8D46ull);  // prop_am_chargingpoint_01a
}

template<class Cast=decltype(&gravityRay)>
inline Target gravityTarget(Ped player,const View& view,Hit direct,bool click,Cast cast=gravityRay,
                            BlockedProp* blocked=nullptr,unsigned now=0,bool continuing=false) {
    if (direct.status!=2 || (direct.hit[0] &&
        (!inWorld(direct.point) || view.depth(direct.point)<=0 ||
         length(direct.point-view.player)>gravityRange))) return {};
    const bool body=direct.hit[0] && direct.id.valid();
    if (body) {
        if (!exists(direct.id)) return {};
        if (ENTITY::IS_ENTITY_A_VEHICLE(direct.id))
            return directCar(player,view,direct,false,click,Selector::gravity);
        if (ENTITY::IS_ENTITY_A_PED(direct.id)) {
            const Vehicle car=occupiedVehicle(player,direct.id);
            if (car.valid()) {
                direct.id=car;
                return directCar(player,view,direct,true,click,Selector::gravity);
            }
            const auto target=candidate(direct.id,player,view,gravityRange);
            if (click && !target.id.valid())
                log("ZPEFM | pedestrian click rejected model %016llx mission %d attached %d scenario %d hit %.2f",
                    static_cast<unsigned long long>(model(direct.id)),ENTITY::IS_ENTITY_A_MISSION_ENTITY(direct.id),
                    ENTITY::IS_ENTITY_ATTACHED(direct.id),PED::IS_PED_USING_ANY_SCENARIO(direct.id,FALSE),
                    length(direct.point-view.player));
            return target;
        }
        if (!ENTITY::IS_ENTITY_AN_OBJECT(direct.id) || ENTITY::IS_ENTITY_ATTACHED(direct.id) ||
            ENTITY::IS_ENTITY_A_MISSION_ENTITY(direct.id)) return acquire(player,view,direct,gravityRange);
    }

    const auto inFront=[&](Vector3 point,float margin=.65f) {
        return !direct.hit[0] || view.depth(point)+margin<view.depth(direct.point);
    };
    auto centre=acquire(player,view,direct,gravityRange);
    if (fixedGravityProp(centre)) centre={};
    if (blocked) centre=blocked->filter(centre,now,continuing);
    if (centre.id.valid() && !body) {
        // An aim-assist handle alone cannot put a target behind the wall.
        if (inFront(centre.at,0.f)) return centre;
        centre={};
    }
    // Keep a deliberate prop hit, unless a visible seated person is
    // directly in front. Distant scenery can sit just beyond a car or ped.
    const bool seatOnly=centre.id.valid() || (direct.hit[0] && length(direct.point-view.player)<5.f);
    for (const auto delta : sightOffsets(view)) {
        const bool upper=delta.z>0.f;
        if (seatOnly && !upper) continue;
        auto side=view;
        const auto direction=view.aim+delta;
        side.aim=direction*(1.f/length(direction));
        auto hit=cast(player,side);
        if (hit.status!=2 || !hit.hit[0] || !inWorld(hit.point) || view.depth(hit.point)<.6f ||
            length(hit.point-view.player)>gravityRange ||
            view.miss(hit.point)>.014f*view.depth(hit.point) || !exists(hit.id)) continue;
        Target target{};
        bool panel=false;
        if (ENTITY::IS_ENTITY_A_PED(hit.id)) {
            const auto car=seatOnly ? Vehicle{} : occupiedVehicle(player,hit.id);
            if (car.valid()) {
                hit.id=car;
                target=directCar(player,side,hit,true,false,Selector::gravity);
            } else target=candidate(hit.id,player,side,gravityRange);
        } else if (!seatOnly && ENTITY::IS_ENTITY_A_VEHICLE(hit.id)) {
            panel=true;
            target=directCar(player,side,hit,false,false,Selector::gravity);
        }
        if (!target.id.valid() || (!target.car() && target.kind!=Kind::person) ||
            view.depth(target.at)<.6f) continue;
        // A car parked tight against a wall can have its centre less than
        // 65 cm in front of it. Require full clearance at the visible panel
        // and keep both the panel and centre on this side of the wall.
        if ((seatOnly || !inFront(hit.point) || !inFront(target.at,panel ? 0.f : .65f)) &&
            (!upper || !upperSeat(view,direct,hit,target))) continue;
        if (ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(player,hit.id,TRUE,FALSE)) return target;
    }
    return centre;
}
}
