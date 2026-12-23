#pragma once
#include "target.hpp"

namespace zpefm {
inline bool screenY(Vector3 point,float& result) {
    alignas(16) float x[4]{},y[4]{};
    if (!GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(point,
            reinterpret_cast<Any>(x),reinterpret_cast<Any>(y))) return false;
    result=y[0];
    return std::isfinite(result);
}

struct SceneCamera {
    View view;
    Vector3 forward,right,up;
    float tanHalfY=0;

    bool sample(const View& current) {
        view=current;
        const auto aim=view.aim;
        const float h=std::hypot(aim.x,aim.y);
        if (!view.valid() || h<.001f) return false;
        forward={aim.x/h,aim.y/h,0};
        right={forward.y,-forward.x,0};
        up={-aim.z*forward.x,-aim.z*forward.y,h};
        return true;
    }

    void calibrate() {
        // Measure camera roll from the projected vertical distances. Using
        // just one screen axis makes the result independent of aspect ratio.
        const auto center=view.eye+view.aim*8.f;
        float c,r,u;
        if (!screenY(center,c) || !screenY(center+right,r) || !screenY(center+up,u)) return;
        const float scale=std::hypot(c-u,r-c);
        if (scale<.025f || scale>.45f) return;
        tanHalfY=1.f/(16.f*scale);
        const float cosine=(c-u)/scale,sine=(r-c)/scale;
        const auto flatRight=right;
        right=flatRight*cosine+up*sine;
        up=up*cosine-flatRight*sine;
    }

    void transform(Vector3 world,float out[3]) const {
        const auto delta=world-view.eye;
        out[0]=dot(delta,right);
        out[1]=dot(delta,up);
        out[2]=dot(delta,view.aim);
    }
};

}
