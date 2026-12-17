#pragma once
#include "physics.hpp"
#include <natives.h>

namespace zpefm {
// Request a hand target each frame. The engine retains locomotion, camera
// and elbow control, and blends the arm back when requests stop.
struct Gesture {
    unsigned grabbed=0;
    bool carrying=false;
    void update(Ped ped, const View& view, bool seek, bool hold, unsigned now, unsigned shotAge) {
        if (hold && !carrying) grabbed=now;
        carrying=hold;
        const bool push=shotAge<290;
        if (!push && !seek && !hold) return;
        const float t=hold ? std::clamp((float(now-grabbed)-160.f)/370.f,0.f,1.f) : 0.f;
        const float curl=t*t*(3.f-2.f*t);
        const float extension=push ? .69f : .58f-.22f*curl;
        const float height=(push ? .52f : .48f-.09f*curl)+.34f*view.aim.z;
        constexpr int rightArm=4;
        const Vector3 offset{.22f,extension,height};
        const auto goal=ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped,offset);
        if (!inWorld(goal) || length(goal-view.player)>2.f) return;
        PED::SET_PED_CAN_ARM_IK(ped,TRUE);
        PED::SET_IK_TARGET(ped,rightArm,{},-1,goal,0,push ? 45 : 105,140);
    }
};
}
