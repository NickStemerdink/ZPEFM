#pragma once
#include "target.hpp"
#include "melee.hpp"
#include "spring.hpp"

namespace zpefm::mad {

// One response to the combined tension on a person, even at a junction.
struct Drag {
    unsigned pulledAt=0;
    bool launching=false;
    bool pulled=false, loaded=false;
    unsigned loadedAt=0;
    static constexpr float towAcceleration=55.f;
    static constexpr float brakeThreshold=20.f;
    Vector3 towing{};

    // Measure the speed along a loaded strand and return the reaction on its source.
    Vector3 tow(Vector3 velocity,Vector3 peer,Vector3 pull,Vector3 reaction,
                bool vehicle,float room,float dt) {
        const float amount=length(pull);
        if (!(amount>.001f)) return vehicle ? Vector3{} : reaction;
        const auto axis=pull*(1.f/amount);
        const float speed=dot(peer,axis);
        if (!(speed>.35f)) return vehicle ? Vector3{} : reaction;
        if (speed>length(towing)) towing=axis*speed;
        const float gap=std::max(0.f,speed-std::max(0.f,dot(velocity,axis)));
        // Tyre friction keeps a pedestrian from starting a parked vehicle.
        if (vehicle) reaction=reaction*(std::min({gap,amount,towAcceleration*dt})/amount);
        if (gap<=brakeThreshold) return reaction;

        // A delayed fall can use up the distance needed to catch up. Share
        // braking with the source only when the remaining stretch demands it.
        // Reserve the last part for normal towing below the braking threshold.
        constexpr float reserve=brakeThreshold*brakeThreshold/(2.f*towAcceleration);
        const float safe=std::sqrt(2.f*Spring::maxAcceleration*std::max(0.f,room-reserve));
        const float brake=std::min(gap-safe,Spring::maxAcceleration*dt);
        return brake>length(reaction) ? axis*(-brake) : reaction;
    }

    void wakeOnPull(const Target& body,unsigned now,float amount,float dt) {
        if (amount<26.f*dt) return;
        if (!loaded || now-loadedAt>=500) PHYSICS::ACTIVATE_PHYSICS(body.id);
        loaded=true;
        loadedAt=now;
    }

    void launchFall(unsigned now) {
        launching=pulled=true;
        pulledAt=now;
        loaded=false;
    }

    void apply(const Target& body,const melee::Frame& frame,Vector3 velocity,Vector3 impulse,float dt,
               bool prone=false) {
        const float amount=length(impulse), speed=length(velocity);
        if (!(dt>0.f && dt<=.08f) || !(amount>0.f) || !std::isfinite(amount) ||
            !std::isfinite(speed) || body.kind!=Kind::person || body.id==frame.held ||
            !body.valid(frame.player) || !PED::IS_PED_HUMAN(body.id) || ENTITY::IS_ENTITY_DEAD(body.id))
            return;

        const float towSpeed=std::max(0.f,dot(towing,impulse)/amount);
        if (!PED::IS_PED_RAGDOLL(body.id)) {
            // Let ZPEFM finish its pending throw. A tether itself never
            // requests a knockout or changes the pedestrian's health.
            if (launching && frame.now-pulledAt<150) return;
            if (amount<26.f*dt || PED::IS_PED_USING_ANY_SCENARIO(body.id,FALSE)) return;
            launching=false;
            pulled=true;
            pulledAt=frame.now;
            if (towSpeed<=9.f && speed<=9.f) {
                // Walking AI can absorb velocity. Guide it in short, swept
                // steps along the ground without lifting it off its feet.
                const float stride=prone ? .04f : std::min(.25f,std::max(3.5f,towSpeed)*dt);
                const auto step=impulse*std::min(.05f,stride/amount);
                body.step({step.x,step.y,0});
                return;
            }
        } else launching=false;
        wakeOnPull(body,frame.now,amount,dt);

        // A full ZPEFM shot needs over 200 m to stop at the towing rate.
        // Brake fast separation using only this tick's projected tow speed.
        const float outward=-dot(velocity,impulse)/amount;
        const float braking=std::max(0.f,towSpeed+outward-brakeThreshold);
        const float budget=std::min(Spring::maxAcceleration*dt,towAcceleration*dt+braking);
        const auto result=velocity+impulse*std::min(1.f,budget/amount);
        const float limit=std::max({9.f,speed,towSpeed});
        const float next=length(result);
        if (std::isfinite(next))
            ENTITY::SET_ENTITY_VELOCITY(body.id,result*std::min(1.f,limit/std::max(next,.01f)));
    }
};

}
