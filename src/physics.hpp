#pragma once
#include <types.h>
#include <algorithm>
#include <cmath>

namespace zpefm {
constexpr float range = 42.f;
constexpr float gravityRange = 180.f;
constexpr float blastSpeed = 150.f;
constexpr float vehicleBlastSpeed = 110.f;
constexpr float minimumSpeed = 3.f;
constexpr unsigned holdDelayMs = 200;
constexpr unsigned fullChargeMs = 1600;
inline float launchSpeed(unsigned durationMs,bool vehicle=false) {
    // The shallow start leaves room for gentle throws before a long throw.
    const float t=float(std::min(durationMs,fullChargeMs))/fullChargeMs;
    const float top=vehicle ? vehicleBlastSpeed : blastSpeed;
    return minimumSpeed+(top-minimumSpeed)*t*t;
}
inline Vector3 operator+(Vector3 a, Vector3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline Vector3 operator-(Vector3 a, Vector3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Vector3 operator*(Vector3 a, float b) { return {a.x*b,a.y*b,a.z*b}; }
inline float dot(Vector3 a, Vector3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline float length(Vector3 v) { return std::sqrt(dot(v,v)); }
inline bool inWorld(Vector3 v) {
    return std::abs(v.x)<30000 && std::abs(v.y)<30000 && std::abs(v.z)<2500;
}

enum class PullMode { solid, guided, ragdoll };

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
    Vector3 anchor(bool car, float standOff=0.f) const {
        // Measure from the player, even while the shoulder camera moves in to aim.
        auto goal=eye+aim*(std::max(0.f,depth(player))+std::max(standOff,car ? 6.4f : 3.6f));
        // Looking down at the ground should not bring a car onto the player's feet.
        const auto horizontal=Vector3{aim.x,aim.y,0};
        const float span=length(horizontal);
        if (aim.z<0) {
            auto forward=span>.001f ? horizontal : Vector3{player.x-eye.x,player.y-eye.y,0.f};
            const float size=length(forward);
            forward=size>.001f ? forward*(1.f/size) : Vector3{0,1,0};
            const float minimum=std::max(standOff,car ? 4.5f : 2.2f);
            goal=goal+forward*std::max(0.f,minimum-dot(goal-player,forward));
        }
        goal.z=std::max(player.z+std::max(standOff*.22f,car ? .95f : .45f),goal.z);
        return goal;
    }
    Vector3 waypoint(Vector3 position, bool car, float standOff=0.f) const {
        const auto goal=anchor(car,standOff);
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
    Vector3 pull(Vector3 position, bool car, float dt, PullMode mode=PullMode::solid, float standOff=0.f) const {
        // Limit the displacement to avoid overshooting during slow frames.
        auto error=waypoint(position,car,standOff)-position;
        const float step=std::isfinite(dt) ? std::clamp(dt,.004f,.2f) : .016f;
        const float gain=(1.f-std::exp(-10.f*step))/step;
        // Ease back to the original speeds on approach. Only speed up actors
        // whose individual steps are collision checked, never loose ragdolls.
        const float boost=std::clamp((length(position-player)-range)/50.f,0.f,1.f);
        const float limit=mode==PullMode::solid ? 38.f+47.f*boost :
                          mode==PullMode::guided ? 9.f+27.f*boost : 9.f;
        auto velocity=error*std::min(gain,limit/std::max(.01f,length(error)));
        velocity.z+=4.9f*step;
        return velocity;
    }
    // A linked prop can be resting against a curb or other debris. Lift it
    // clear before pulling at full speed. Keep collisions active throughout.
    static constexpr unsigned liftMs=420;
    Vector3 liftProp(Vector3 position,Vector3 velocity,unsigned age) const {
        if (age>=liftMs) return velocity;
        const float t=float(age)/liftMs;
        const float ramp=t*t*(3.f-2.f*t);
        const float speed=length(velocity);
        velocity=velocity*std::min(1.f,(1.8f+speed*ramp)/std::max(.01f,speed));
        if (length(position-anchor(false))>1.5f) {
            const float rise=std::clamp((player.z+.85f-position.z)*5.f,0.f,3.2f);
            if (rise>0) velocity.z=std::max(velocity.z,rise*(1.f-ramp));
        }
        return velocity;
    }
    Vector3 launch(unsigned durationMs,bool vehicle=false) const { return aim*launchSpeed(durationMs,vehicle); }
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
