#pragma once
#include "player_contact.hpp"
#include "melee.hpp"

namespace zpefm::mad {

// Keep the walking response separate from the much stronger traffic
// spring. At a crossing only one strand can push the player per step.
struct PlayerSpring {
    uint64_t serial=0;
    PlayerContact contact{};
    Vector3 previous{},correction{};
    unsigned began=0,sampled=0,pressed=0;
    float bendAmount=0,pressure=0;
    bool ready=false;

    bool deflect(uint64_t id,const Band& band,Vector3& bend) const {
        if (!serial || serial!=id || bendAmount<=.0005f) return false;
        bend=band.point(contact.u)-contact.normal*bendAmount;
        return true;
    }

    // Only the first impact gives a kick. Keeping forward held can flex
    // the band again, but it cannot repeat the kick or change sides.
    bool constrain(const Band& band,Vector3 travel,float dt) {
        auto local=band;
        local.a=local.a-previous;
        local.b=local.b-previous;
        const PlayerSection section(local);
        auto n=section.normal;
        const float alignment=dot(n,contact.normal);
        if (std::abs(alignment)<.5f) return false;
        if (alignment<0) n=n*(-1.f);
        const float distance=-dot(section.delta,n);
        // Beyond an end or near head/foot height, the rounded capsule
        // leaves less rubber to push against. Release when clear.
        const auto edge=section.delta+n*distance;
        const float radius=PlayerSection::bodyRadius+band.radius;
        const float space=radius*radius-dot(edge,edge);
        if (!(space>.0001f)) return false;
        const float reach=std::sqrt(space);
        if (distance>reach+.16f) return false;

        const float speed=std::min(contact.speed,8.f);
        const float give=std::min(.15f,.065f+speed*.026f);
        const auto age=sampled-began;
        const float load=std::clamp(give*1000.f/std::max(.1f,speed),25.f,90.f);
        const auto smooth=[](float t) {
            t=std::clamp(t,0.f,1.f);
            return t*t*(3.f-2.f*t);
        };
        const float rebound=smooth((age-load)/145.f);
        const float settle=smooth((age-load-145.f)/130.f);
        const float compression=give-(give+.08f)*rebound+.08f*settle;
        const float into=-dot(travel,n);
        // The game can repeat the last transform right after a correction.
        // Hold the peak briefly instead of pumping the band every other tick.
        const float input=std::clamp(into/(dt*1.6f),0.f,1.f);
        if (sampled-pressed>120) pressure=std::max(0.f,pressure-dt*7.f);
        if (input>=pressure && input>.01f) { pressure=input; pressed=sampled; }
        const float stretch=compression+.075f*settle*pressure;
        const float goal=reach*(1.f-stretch/radius);

        // Cancel only movement through the strand, even on a long frame.
        // The extra spring displacement is capped independently. A passing
        // vehicle must never use its cable to teleport the player.
        const float limit=std::min(.85f,std::max(0.f,into)+std::min(.10f,dt*2.7f));
        const float shift=into<-.04f*dt ? 0.f : std::clamp(goal-distance,0.f,limit);
        if (distance+shift<-.01f) return false;
        correction=n*shift;
        contact.normal=n;
        contact.u=section.u;
        bendAmount=std::clamp(reach-distance-shift,0.f,.25f);
        return true;
    }
};

inline bool walking(Ped ped) {
    return PED::IS_PED_ON_FOOT(ped) && !PED::IS_PED_GETTING_INTO_A_VEHICLE(ped) &&
        !PED::IS_PED_RAGDOLL(ped) && !PED::IS_PED_JUMPING(ped) &&
        !PED::IS_PED_FALLING(ped) && !PED::IS_PED_CLIMBING(ped) &&
        !PED::IS_PED_VAULTING(ped) && !PED::IS_PED_SWIMMING(ped);
}

#ifdef _WIN32
inline bool nudge(Ped player,Vector3 origin,Vector3 step) {
    const auto distance=length(step);
    if (!(distance>.0004f && distance<=.851f) || !inWorld(origin+step)) return false;
    const auto ahead=step*(1.f+.30f/distance);
    for (float height : {-.52f,.32f}) {
        const auto start=origin+Vector3{0,0,height};
        const auto obstacle=trace(player,start,start+ahead);
        if (obstacle.status!=2 || obstacle.hit[0]) return false;
    }
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(player,origin+step,TRUE,TRUE,FALSE,0.f);
    return true;
}
#endif
}
