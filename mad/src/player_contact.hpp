#pragma once
#include "band.hpp"

namespace zpefm::mad {

struct PlayerContact {
    bool hit=false;
    Vector3 normal{}; // Horizontal, back towards the side the player came from.
    float u=0, penetration=0, speed=0, fraction=0;
};

// Relative to a standing player's centre. Use the same capsule for the
// initial sweep and for continued pressure while sliding along the band.
struct PlayerSection {
    static constexpr float bodyRadius=.23f, feet=-.72f, shoulders=.60f;
    Vector3 delta{},normal{};
    float u=0;

    explicit PlayerSection(const Band& line) {
        const auto axis=line.b-line.a;
        const Vector3 side{-axis.y,axis.x,0};
        const float width2=dot(side,side), span2=dot(axis,axis);
        if (span2<.16f) return;
        u=width2<.000001f ? line.nearest({}) :
            std::clamp(-(line.a.x*axis.x+line.a.y*axis.y)/width2,0.f,1.f);
        const float z=line.point(u).z;
        if (z<feet || z>shoulders) u=line.nearest({0,0,std::clamp(z,feet,shoulders)});
        delta=line.point(u);
        delta.z-=std::clamp(delta.z,feet,shoulders);
        normal=width2<.0025f*span2 ? Vector3{-delta.x,-delta.y,0} : side;
        const float magnitude=length(normal);
        if (magnitude<.0001f) { normal={}; return; }
        normal=normal*(1.f/magnitude);
    }
};

// Sweep a standing capsule against the moving, sagging span. Work relative
// to the player to preserve precision far from the map origin. No natives
// or player state changes here, even when the two paths cross in one tick.
inline PlayerContact playerContact(Vector3 previous,Vector3 current,
                                   const Band& before,const Band& after,float dt) {
    const auto valid=[](const Band& b) {
        return inWorld(b.a) && inWorld(b.b) && b.radius>0 && b.radius<=.2f &&
               b.drop>=0 && b.drop<=1.f && length(b.b-b.a)>=.4f;
    };
    if (!(dt>0 && dt<=.12f) || !inWorld(previous) || !inWorld(current) ||
        !valid(before) || !valid(after)) return {};
    const auto walk=current-previous;
    const auto da=after.a-before.a, db=after.b-before.b;
    if (length(walk)>.35f+17.f*dt || std::max(length(da),length(db))>.50f+45.f*dt)
        return {}; // Respawn, missing samples or a discontinuous socket.
    const auto a=before.a-previous, b=before.b-previous;
    const auto va=da-walk, vb=db-walk;
    const float fall=after.drop-before.drop, growth=after.radius-before.radius;
    // Every material point moves by at most this much in a frame.
    const float travel=std::max(length(va),length(vb))+std::abs(fall)+std::abs(growth);
    if (travel<.06f*dt) return {};

    float t=0;
    for (unsigned step=0;step<24;++step) {
        Band line;
        line.a=a+va*t;
        line.b=b+vb*t;
        line.drop=before.drop+fall*t;
        const PlayerSection section(line);
        const auto delta=section.delta;
        const auto u=section.u;
        const float gap=length(delta)-(PlayerSection::bodyRadius+before.radius+growth*t);
        if (gap>.001f) {
            // Advance only through space known to be clear. Most spans
            // are farther away than the whole sweep and exit immediately.
            if (t>=1 || gap>travel*(1-t)+.001f) return {};
            t=std::min(1.f,t+gap/travel);
            continue;
        }

        // A sideways brush while walking along a cable should not shove
        // the player. A nearly vertical cable instead has a radial normal.
        auto normal=section.normal;
        if (dot(normal,delta)>0) normal=normal*(-1.f);
        const auto motion=va*(1-u)+vb*u;
        const float approach=dot(normal,motion);
        if (approach<.06f*dt || dot(normal,delta)>=-.00001f ||
            motion.x*delta.x+motion.y*delta.y>=0) return {};
        return {true,normal,u,std::clamp((1-t)*approach-gap,0.f,.46f),approach/dt,t};
    }
    return {};
}
}
