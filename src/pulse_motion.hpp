#pragma once
#include "physics.hpp"

namespace zpefm::pulse {
constexpr unsigned windup=90;
constexpr float speed=68.f, reach=90.f, fadeEnd=96.f, cone=.70710678f;

inline float powerFor(unsigned chargeMs) {
    // Keep the soft end near 5 m/s for cars and 7 m/s for lighter targets.
    constexpr float minimum=.035f;
    const float t=std::min(chargeMs,fullChargeMs)/float(fullChargeMs);
    return minimum+(1.f-minimum)*t*t;
}

inline Vector3 launchVelocity(Vector3 axis,float power,Vector3 delta,float distance,bool vehicle) {
    const auto outward=delta*(1.f/distance);
    // Even at the far rim a full wave beats a single throw (1.30 * .95 * .90).
    const float fraction=distance/reach;
    const float falloff=1.f-.05f*fraction*fraction;
    const float flank=.90f+.10f*std::clamp((dot(axis,outward)-cone)/(1.f-cone),0.f,1.f);
    const float top=1.30f*(vehicle ? vehicleBlastSpeed : blastSpeed);
    Vector3 direction=outward*.70f+axis*.30f;
    direction.z=std::max(direction.z,-.12f)+(vehicle ? .36f : .45f);
    return direction*(top*power*falloff*flank/length(direction));
}
}
