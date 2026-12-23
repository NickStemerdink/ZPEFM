#pragma once
#include "target.hpp"
#include "melee.hpp"
#include "band.hpp"

namespace zpefm::mad {

inline Target passingBody(Entity id,Ped player) {
    if (!exists(id) || id==player) return {};
    Kind kind=Kind::object;
    if (ENTITY::IS_ENTITY_A_VEHICLE(id)) kind=Kind::vehicle;
    else if (ENTITY::IS_ENTITY_A_PED(id)) {
        if (!PED::IS_PED_HUMAN(id)) return {};
        kind=Kind::person;
    } else if (!ENTITY::IS_ENTITY_AN_OBJECT(id)) return {};
    const Target body{id,model(id),kind,ENTITY::GET_ENTITY_COORDS(id,FALSE)};
    return inWorld(body.at) && body.valid(player) ? body : Target{};
}

// A ZPEFM throw can travel several metres between frames. Follow the
// released body briefly and sweep its path against the band, including the movement of its ends.
struct Flight {
    Target body{};
    Vector3 from{},contact{},departure{};
    unsigned seen=0, sampled=0, elapsed=0;
    uint64_t source=0;
    bool sweeping=false;

    float radius() const { return body.car() ? 1.05f : body.actor() ? .44f : .32f; }

    bool update(const melee::Frame& f) {
        sweeping=false;
        elapsed=f.now-sampled;
        if (!elapsed) return true;
        if (f.now-seen>1800 || elapsed>120 || !body.valid(f.player)) return false;
        from=body.at;
        body.at=ENTITY::GET_ENTITY_COORDS(body.id,FALSE);
        if (!inWorld(body.at) || length(body.at-from)>2.f+.25f*elapsed) return false;
        sampled=f.now;
        sweeping=length(body.at-from)>.0001f;
        // The cable is drawn back through its original plane on release.
        // Ignore that crossing, then allow even this same cable to catch
        // the body again after it has cleared the outgoing side.
        if (source && dot(from-contact,departure)>radius()+.25f) source=0;
        return true;
    }

    // Test the finite segment including its two round ends. A walker has
    // a vertical body, so a band at the knees must still catch the legs.
    bool crosses(Vector3 a,Vector3 b,Vector3& contact,float& first,float thickness,
                 bool walker=false,bool touched=false) const {
        auto span=b-a, travel=body.at-from, toBand=a-from;
        if (walker) span.z=travel.z=toBand.z=0;
        const float span2=dot(span,span);
        const float travel2=dot(travel,travel);
        if (span2<.00001f || travel2<1.e-8f) return false;
        const auto across=travel-span*(dot(travel,span)/span2);
        const auto speed2=dot(across,across);
        if (speed2<1.e-8f || (!touched && dot(toBand,across)<=0)) return false;
        float t=std::clamp(dot(toBand,across)/speed2,0.f,1.f);
        const float u=std::clamp(dot(travel*t-toBand,span)/span2,0.f,1.f);
        const auto offset=toBand+span*u;
        if (u<=0 || u>=1) t=std::clamp(dot(offset,travel)/travel2,0.f,1.f);
        if (t>=first || (!touched && t<=0) ||
            length(offset-travel*t)>(walker ? .20f : radius())+thickness) return false;
        const auto point=a+(b-a)*u;
        if (walker && std::abs(point.z-(from.z+(body.at.z-from.z)*t))>.90f+thickness) return false;
        contact=point;
        first=t;
        return true;
    }

    bool sweep(const Band& band,Vector3 travelA,Vector3 travelB,Vector3& contact,
               float& first,bool walker=false,bool touched=false) const {
        if (!elapsed || (!sweeping && !dot(travelA,travelA) && !dot(travelB,travelB))) return false;
        if (length(band.b-band.a)<.4f) return false;
        // A rotating span has little motion at the pole and a lot at the
        // moving end. Bound the error of each local relative-motion test.
        const int parts=std::max(band.drop>.04f ? 5 : 1,
            std::clamp(int(std::ceil(length(travelB-travelA)/.20f)),1,24));
        bool hit=false;
        auto relative=*this;
        for (int i=0;i<parts;++i) {
            const float u=(i+.5f)/parts;
            relative.from=from+travelA*(1-u)+travelB*u;
            hit|=relative.crosses(band.point(float(i)/parts),band.point(float(i+1)/parts),
                                  contact,first,band.radius,walker,touched);
        }
        return hit;
    }
};

// Keep short, link-specific observations separate from ZPEFM shots so
// passing traffic can never evict a throw or start a ricochet by itself.
struct Passer {
    Flight path{};
    uint64_t serial=0;
    bool touched=false;
};

// Take one half cycle of a damped spring. Sliding along the cable survives
// the impact. A fast throw has a shorter contact so it cannot stretch far
// through the scenery even at 150 m/s.
struct Rebound {
    Vector3 along{}, incoming{};
    float duration=0;
    bool begin(Vector3 span,Vector3 velocity) {
        const auto axis=span*(1.f/std::max(.01f,length(span)));
        along=axis*dot(axis,velocity);
        incoming=velocity-along;
        const float speed=length(incoming);
        if (!(speed>=.65f && speed<=200.f)) return false;
        duration=std::clamp(24.f/speed,.15f,.27f);
        return true;
    }
    static constexpr float pi=3.14159265f, damping=.20f;

    // Flatten the peak of the stretch. A fast throw spends longer near
    // maximum deflection without driving the vehicle deep into scenery.
    float displacement(float age) const {
        if (age>=duration) return -(age-duration)*std::exp(-damping);
        const float t=age/duration, s=std::sin(pi*t);
        return (duration/pi)*std::exp(-damping*t)*s*(1.f-.27f*s*s);
    }
    // A fast throw can already be several metres past the line when
    // sampled. Start partway up the spring curve instead of adding a
    // second full stretch. Search only the rising side, to within 1 ms.
    unsigned elapsedAt(float travelTime) const {
        float low=0, high=.42f*duration;
        while (high-low>.001f) {
            const float mid=.5f*(low+high);
            if (displacement(mid)<travelTime) low=mid;
            else high=mid;
        }
        return unsigned(low*1000.f);
    }
    Vector3 velocity(float age,float step=0.f) const {
        if (age>=duration) return along-incoming*std::exp(-damping);
        // Integrate over the next tick to avoid an extra frame of full
        // forward speed when a cable catches a car at low frame rates.
        if (step>.001f)
            return along+incoming*((displacement(age+step)-displacement(age))/step);
        const float t=age/duration, s=std::sin(pi*t);
        const float slope=std::cos(pi*t)*(1.f-.81f*s*s)-damping/pi*s*(1.f-.27f*s*s);
        return along+incoming*(std::exp(-damping*t)*slope);
    }
};

// A short, damped vibration after the vehicle has left the cable. Keep
// the ends fixed and never feed the vibration back into the physics.
struct Vibration {
    Vector3 center{},offset{};
    unsigned began=0;
    static constexpr unsigned duration=620;

    void start(Vector3 a,Vector3 b,Vector3 hit,Vector3 incoming,unsigned now) {
        const auto axis=b-a;
        const float speed=length(incoming);
        *this={};
        if (speed<3.f || length(axis)<.6f) return;
        center=a+axis*std::clamp(dot(hit-a,axis)/dot(axis,axis),.06f,.94f);
        const float amplitude=std::min({.009f*speed,.78f,.12f*length(axis)});
        // A purely horizontal return seen head-on projects to almost
        // nothing. Let the released cable flick upwards a little too.
        const auto up=Vector3{0,0,1}-axis*(axis.z/dot(axis,axis));
        const auto motion=incoming*(-1.f/speed)+up*.36f;
        offset=motion*(amplitude/length(motion));
        began=now;
    }

    bool sample(unsigned now,Vector3& result) {
        if (dot(offset,offset)==0.f) return false;
        const unsigned elapsed=now-began;
        if (elapsed>=duration) { offset={}; return false; }
        const float t=elapsed*.001f;
        const float wave=std::sin(2*Rebound::pi*4.8f*t)*std::exp(-5.4f*t);
        result=center+offset*(wave*(1.f-float(elapsed)/duration));
        return true;
    }
};

// Suppress repeated traffic probes on the same body. A swept crossing
// after separation is a new hit, even during the traffic cooldown.
struct Contacts {
    struct Entry { Entity id{}; unsigned when=0; };
    std::array<Entry,32> recent{};
    bool ready(Entity id,unsigned now) const {
        for (const auto& entry : recent)
            if (entry.id==id && now-entry.when<950) return false;
        return true;
    }
    bool take(Entity id,unsigned now,bool swept=false) {
        Entry* available=nullptr;
        for (auto& entry : recent) {
            if (!entry.id.valid() || now-entry.when>=950) available=&entry;
            else if (entry.id==id) {
                if (!swept || entry.when==now) return false;
                entry.when=now;
                return true;
            }
        }
        if (!available) return false;
        *available={id,now};
        return true;
    }
};

// Only a free bystander crossing a band can trip. Keep the health
// check independent of both the band and the attached bodies.
struct Trip {
    Target body{};
    unsigned started=0;
    int before=0;

    // The fall task can set health to exactly 10 a few ticks later.
    // Undo only that transition, once, before applying motion.
    // Never resurrect a ped, undo a later collision or write to a reused ID.
    void settle(const melee::Frame& frame) {
        if (!before) return;
        const unsigned age=frame.now-started;
        if (!age) return;
        const int health=before;
        before=0;
        // A new grip cancels further pulling, but the fall requested on
        // the preceding tick can still complete on the pickup frame.
        if (age>120 || body.kind!=Kind::person ||
            !body.valid(frame.player) || ENTITY::IS_ENTITY_DEAD(body.id)) return;
        const int current=ENTITY::GET_ENTITY_HEALTH(body.id);
        const bool falling=PED::IS_PED_RAGDOLL(body.id);
        // The task can report 10 before the ragdoll flag appears. Wait
        // briefly for both signals, cancelling on any other health change.
        if (!falling && (current==health || current==10) && age<65) {
            before=health;
            return;
        }
        if (!falling || current!=10) return;
        ENTITY::SET_ENTITY_HEALTH(body.id,health,Entity{},FALSE,FALSE);
#ifdef MAD_TEST
        log("MAD | trip fall +%u ms hp %d",age,ENTITY::GET_ENTITY_HEALTH(body.id));
#endif
    }
};

struct Trips {
    std::array<Trip,12> pending{};
    void settle(const melee::Frame& f) {
        for (auto& trip : pending) if (trip.before) trip.settle(f);
    }
    bool start(const Target& body,const melee::Frame& f,Vector3 across) {
        const auto speed=length(across);
        if (!(speed>0.f) || !std::isfinite(speed) || body.kind!=Kind::person ||
            body.id==f.held || !body.valid(f.player) || !PED::IS_PED_HUMAN(body.id) ||
            !body.upright()) return false;
        for (auto& trip : pending) if (!trip.before) {
            const int health=ENTITY::GET_ENTITY_HEALTH(body.id);
            if (health<=10) return false;
            trip={body,f.now,health};
            PHYSICS::ACTIVATE_PHYSICS(body.id);
            TASK::TASK_KNOCKED_OUT(body.id,1200,TRUE);
            return true;
        }
        return false;
    }
};

// A contact on movable supports shares its change in momentum with the
// two ends in proportion to the contact position and the inverse masses.
struct Support {
    Vector3 velocity{};
    float a=0,b=0,share=1;
};

struct Impact {
    Target body{};
    Vector3 contact{}, origin{}, prior{};
    Rebound spring{};
    unsigned began=0, sampled=0, elapsed=0;
    bool released=false,tripped=false;
    Support support{};
    Vector3 lastVelocity{},reaction{};
    float u=.5f;

    bool active() const { return body.id.valid(); }
    Vector3 bend() const { return contact+(body.at-origin); }

    void catchBody(Target target,Vector3 at,unsigned now,float position=.5f) {
        *this={};
        body=target;
        prior=origin=target.at;
        contact=at;
        u=position;
        began=sampled=now;
    }

    // Both projection and response use the same current position. At high
    // throw speeds one frame of lag can put the bend several metres behind.
    bool sample(const melee::Frame& f) {
        if (sampled==f.now) return true;
        if (!body.valid(f.player) || f.now-sampled>120) return false;
        elapsed=f.now-sampled;
        prior=body.at;
        body.at=ENTITY::GET_ENTITY_COORDS(body.id,FALSE);
        if (!inWorld(body.at) || length(body.at-prior)>2.f+.25f*(f.now-sampled)) return false;
        sampled=f.now;
        return true;
    }

    // Swept hits already have a direction on their first frame.
    bool advance(const melee::Frame& f,Vector3 span,const Support& lane,Contacts& contacts,
                 const Vector3* previous=nullptr,float fraction=1.f) {
        reaction={};
        if (!sample(f)) return false;
        if (!spring.duration) {
            const auto travel=body.at-(previous ? *previous : prior);
            const float distance=length(travel);
            if (previous && distance>32.f) return false;
            float speed=ENTITY::GET_ENTITY_SPEED(body.id);
            if (!(speed>=0 && speed<=200.f) || length(span)<.4f) return false;
            // Walking animations sometimes report a stationary physics
            // body. Only fall back to measured travel for upright walkers.
            if (speed<.15f && body.upright() && elapsed)
                speed=std::min(12.f,1000.f*distance/elapsed);
            if (distance<.001f && (speed>.1f || length(lane.velocity)<.15f)) return f.now-began<75;
            lastVelocity=distance<.001f ? Vector3{} : travel*(speed/distance);
            support=lane;
            const auto relative=lastVelocity-support.velocity;
            if (body.upright()) {
                // A slow walker crossing a band can trip even below the
                // minimum spring speed. Ignore parallel travel and foot bob.
                const float xy=std::hypot(span.x,span.y);
                if (xy<.1f) return false;
                const Vector3 normal{-span.y/xy,span.x/xy,0};
                const float crossing=dot(relative,normal);
                if (std::abs(crossing)<.15f || std::abs(crossing)<.12f*length(relative)) return false;
                spring.incoming=normal*crossing;
                tripped=contacts.ready(body.id,f.now);
                return false;
            }
            if (!spring.begin(span,relative) ||
                !contacts.take(body.id,f.now,previous && !body.actor())) return false;
            began=f.now;
            if (previous && fraction<1.f && speed>.01f) {
                origin=*previous+travel*fraction;
                began-=spring.elapsedAt(distance*(1.f-fraction)/speed);
            }
            log("MAD | caught %s across %.1f m/s",body.label(),length(spring.incoming));
        }
        const float age=(f.now-began)*.001f;
        const auto relative=spring.velocity(age,std::min(.05f,elapsed*.001f));
        const auto velocity=support.velocity+(spring.along+spring.incoming)*(1-support.share)
                            +relative*support.share;
        if (!std::isfinite(length(velocity)) || length(velocity)>200.f) return false;
        reaction=lastVelocity-velocity;
        lastVelocity=velocity;
        ENTITY::SET_ENTITY_VELOCITY(body.id,velocity);
        if (age<spring.duration) return true;
        released=true;
        log("MAD | released %s across %.1f m/s",body.label(),
            dot(velocity,spring.incoming)/length(spring.incoming));
        return false;
    }
};
}
