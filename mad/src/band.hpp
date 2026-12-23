#pragma once
#include "physics.hpp"

namespace zpefm::mad {

// The outer radius bounds the oval profile for contact tests. Both axes
// shrink under tension to preserve the volume of the rubber.
inline constexpr float bandRadius=.0425f;
inline constexpr float gripRadius=bandRadius*(11.f/17.f);
inline float rubberRadius(float distance,float stretch) {
    const float ratio=std::max(.16f,1.f-std::max(0.f,stretch)/std::max(.01f,distance));
    return bandRadius*std::sqrt(ratio);
}

struct Band {
    Vector3 a{},b{};
    float drop=0, radius=bandRadius;

    Band()=default;
    Band(Vector3 start,Vector3 end,float stretch,bool taut) : a(start),b(end) {
        const auto distance=length(b-a);
        radius=rubberRadius(distance,stretch);
        if (taut) return;
        const float slack=std::clamp(1.f-stretch/.4f,0.f,1.f);
        drop=slack*std::clamp(.015f*distance-.15f*stretch,0.f,std::min(.75f,.17f*distance));
    }
    Vector3 point(float u) const {
        auto p=a+(b-a)*u;
        p.z-=4*u*(1-u)*drop;
        return p;
    }
    Vector3 tangent(float u) const {
        auto d=b-a;
        d.z-=4*(1-2*u)*drop;
        return d;
    }
    float nearest(Vector3 p) const {
        const auto axis=b-a;
        float u=std::clamp(dot(p-a,axis)/std::max(.0001f,dot(axis,axis)),0.f,1.f);
        for (int i=0;drop>0 && i<3;++i) {
            const auto v=tangent(u);
            u=std::clamp(u+dot(p-point(u),v)/std::max(.0001f,dot(v,v)),0.f,1.f);
        }
        return u;
    }
};
}
