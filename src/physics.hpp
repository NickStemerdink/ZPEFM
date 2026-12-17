#pragma once
#include <types.h>
#include <algorithm>
#include <cmath>

namespace zpefm {
constexpr float range = 42.f;
constexpr float blastSpeed = 150.f;
constexpr float minimumSpeed = 3.f;
constexpr unsigned holdDelayMs = 200;
constexpr unsigned fullChargeMs = 1600;
inline float launchSpeed(unsigned durationMs) {
    // The shallow start leaves room for gentle throws before a long throw.
    const float t=float(std::min(durationMs,fullChargeMs))/fullChargeMs;
    return minimumSpeed+(blastSpeed-minimumSpeed)*t*t;
}
inline Vector3 operator+(Vector3 a, Vector3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline Vector3 operator-(Vector3 a, Vector3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Vector3 operator*(Vector3 a, float b) { return {a.x*b,a.y*b,a.z*b}; }
inline float dot(Vector3 a, Vector3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline float length(Vector3 v) { return std::sqrt(dot(v,v)); }
inline bool inWorld(Vector3 v) {
    return std::abs(v.x)<30000 && std::abs(v.y)<30000 && std::abs(v.z)<2500;
}

struct View {
    Vector3 player, eye, aim;
    static Vector3 direction(Vector3 angles) {
        const float h=std::cos(angles.x);
        return {-std::sin(angles.z)*h,std::cos(angles.z)*h,std::sin(angles.x)};
    }
    bool valid() const {
        return inWorld(player) && (player.x!=0 || player.y!=0) && inWorld(eye)
            && length(eye-player)<12.f && std::abs(length(aim)-1)<.01f;
    }
    float depth(Vector3 p) const { return dot(p-eye,aim); }
    float miss(Vector3 p) const { return length(p-eye-aim*depth(p)); }
    Vector3 anchor(bool car) const {
        // Measure from the player, even while the shoulder camera moves in to aim.
        auto goal=eye+aim*(std::max(0.f,depth(player))+(car ? 6.4f : 3.6f));
        // Looking down at the ground should not bring a car onto the player's feet.
        const auto horizontal=Vector3{aim.x,aim.y,0};
        const float span=length(horizontal);
        if (aim.z<0 && span>.001f) {
            const auto forward=horizontal*(1.f/span);
            goal=goal+forward*std::max(0.f,(car ? 4.5f : 2.2f)-dot(goal-player,forward));
        }
        goal.z=std::max(player.z+(car ? .95f : .45f),goal.z);
        return goal;
    }
    Vector3 waypoint(Vector3 position, bool car) const {
        const auto goal=anchor(car);
        const auto before=position-player, after=goal-player;
        const float a=length(before), b=length(after);
        if (a<.2f || b<.2f || dot(before,after)>=.5f*a*b) return goal;
        // Follow a wide turn in arcs instead of dragging the body through
        // the player when the camera turns more than 60 degrees in one swing.
        const auto radial=before*(1.f/a);
        auto tangent=after-radial*dot(after,radial);
        if (length(tangent)<.01f) tangent={-radial.y,radial.x,0};
        if (length(tangent)<.01f) tangent={1,0,0};
        return player+(radial*.5f+tangent*(.8660254f/length(tangent)))*b;
    }
    Vector3 pull(Vector3 position, bool car, float dt, bool actor=false) const {
        // Limit the displacement to avoid overshooting during slow frames.
        auto error=waypoint(position,car)-position;
        const float step=std::isfinite(dt) ? std::clamp(dt,.004f,.2f) : .016f;
        const float gain=(1.f-std::exp(-10.f*step))/step;
        // A slower approach keeps pedestrians from slamming into nearby scenery.
        const float limit=actor ? 9.f : 38.f;
        auto velocity=error*std::min(gain,limit/std::max(.01f,length(error)));
        velocity.z+=4.9f*step;
        return velocity;
    }
    Vector3 launch(unsigned durationMs) const { return aim*launchSpeed(durationMs); }
};

// Some scenery has a collision body but is bolted down. Let it sleep again
// instead of pushing on the same spot indefinitely or claiming a false lock.
struct Motion {
    Vector3 last{};
    unsigned since=0;
    bool stalled(unsigned now, Vector3 position, Vector3 goal) {
        if (length(position-goal)<.65f || length(position-last)>.18f) {
            last=position;
            since=now;
        }
        return now-since>550;
    }
};

// Each hold can grab a single target. After a launch or interruption, a button
// still down must not snatch that same object back out of the air.
struct Trigger {
    bool latched=false, wasDown=false, charging=false;
    bool pull=false, fire=false;
    unsigned started=0, chargeMs=0;
    void update(bool active, bool gripping, bool shooting, unsigned wall) {
        fire=false;
        if (!active) {
            latched=gripping;
            pull=charging=false;
            wasDown=shooting;
            return;
        }
        // Releasing grip first drops the object and cancels its pending launch.
        if (pull && !gripping) charging=false;
        if (!gripping) latched=false;
        if (shooting && !wasDown && !latched) {
            charging=true;
            started=wall;
        }
        if (!shooting && charging) {
            fire=true;
            const unsigned elapsed=wall-started;
            chargeMs=elapsed<holdDelayMs ? fullChargeMs : std::min(elapsed-holdDelayMs,fullChargeMs);
            charging=false;
            latched=gripping;
        }
        pull=gripping && !latched;
        wasDown=shooting;
    }
};
}
