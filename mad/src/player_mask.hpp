#pragma once
#include "physics.hpp"

namespace zpefm::mad {

// A standing silhouette relative to the player's root. Build once per view.
class PlayerMask {
    Vector3 eye{}, aim{}, offset{}, side{};
    bool enabled=false;

public:
    PlayerMask()=default;
    explicit PlayerMask(const View& view) : eye(view.eye),aim(view.aim),offset(eye-view.player) {
        if (!view.valid()) return;
        const float horizontal=std::hypot(offset.x,offset.y);
        // A first-person camera is near the head. Do not mask an overhead
        // camera just because its horizontal distance is also near zero.
        if (horizontal<.43f && offset.z> -1.f && offset.z<1.17f) return;
        side=horizontal>.001f ? Vector3{-offset.y,offset.x,0.f}*(1.f/horizontal) : Vector3{1,0,0};
        enabled=true;
    }

    bool hides(Vector3 worldPoint,float margin=0.f) const {
        if (!enabled || !inWorld(worldPoint) || !std::isfinite(margin)) return false;
        const auto ray=worldPoint-eye;
        const float squared=dot(ray,ray);
        if (squared<.000001f || dot(ray,aim)<=0.f) return false;
        const float inv=1.f/squared;
        const auto closest=[&](Vector3 from) {
            const auto v=from+ray*std::clamp(-dot(from,ray)*inv,0.f,1.f);
            return dot(v,v);
        };
        // Reject most cable samples with one segment/sphere test.
        // A radius at the band projects to a smaller margin at the player.
        margin=std::max(0.f,margin)*std::clamp(-dot(offset,ray)*inv,0.f,1.f);
        if (closest(offset)>(1.f+margin)*(1.f+margin)) return false;

        const float xy=ray.x*ray.x+ray.y*ray.y;
        const float invXY=xy>0.f ? 1.f/xy : 0.f;
        const auto capsule=[&](float lateral,float bottom,float top,float radius) {
            auto from=offset-side*lateral;
            // Find the closest pass in plan view. If it lies above or below
            // the axis, the nearest point on the axis is its rounded end.
            const float t=std::clamp(-(from.x*ray.x+from.y*ray.y)*invXY,0.f,1.f);
            from.z-=std::clamp(from.z+t*ray.z,bottom,top);
            return closest(from)<=(radius+margin)*(radius+margin);
        };
        if (capsule(0.f,-.07f,.34f,.218f) || capsule(0.f,.69f,.77f,.155f)) return true;
        for (float sign : {-1.f,1.f}) {
            if (capsule(sign*.20f,.10f,.45f,.115f) || // shoulders and upper arms
                capsule(sign*.095f,-.79f,-.13f,.11f)) return true; // legs
        }
        return false;
    }
};

}
