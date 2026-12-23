#pragma once
#include "physics.hpp"

namespace zpefm {

struct Spring {
    float rest=0.f;
    static constexpr float breakStretch=42.f;
    static constexpr float reelSpeed=10.f;
    static constexpr float maxAcceleration=360.f;

    void reel(float dt) {
        if (rest>1.25f && dt>0 && std::isfinite(dt))
            rest=std::max(1.25f,rest-reelSpeed*std::min(dt,.08f));
    }

    // Both vectors run from A to B. Add impulse to A and subtract it from B.
    bool step(Vector3 span, Vector3 relative, float dt, Vector3& impulse) const {
        impulse={};
        const float distance=length(span);
        const float stretch=distance-rest;
        if (!(rest>=0) || !std::isfinite(stretch) || stretch>breakStretch) return false;
        if (stretch<0 || distance<.001f || !(dt>0) || !std::isfinite(dt)) return true;
        const auto axis=span*(1.f/distance);
        const float outward=dot(relative,axis);
        if (!std::isfinite(outward)) return false;

        // Solve spring and damping together using the end-of-step relative
        // speed. This keeps the response stable across long frames. A cable
        // cannot push, even when its endpoints are closing rapidly.
        constexpr float stiffness=81.f, damping=16.f;
        dt=std::min(dt,.08f);
        const float drag=damping+dt*stiffness;
        const float acceleration=.5f*(stiffness*stretch+drag*outward)/(1.f+dt*drag);
        impulse=axis*(dt*std::clamp(acceleration,0.f,maxAcceleration));
        return true;
    }
};

}
