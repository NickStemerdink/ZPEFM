#pragma once
#include "hud.hpp"
#include "target.hpp"
#include "player_mask.hpp"
#include "band.hpp"
#include <array>
#include <limits>

namespace zpefm::mad {

inline constexpr float cutRadius=.015f;
inline constexpr float screenAspect=16.f/9.f;

struct Point {
    float x=.5f, y=.5f;
    bool valid=true;
    bool inside() const { return valid && x>=0 && x<=1 && y>=0 && y<=1; }
};

inline Point project(Vector3 position) {
    alignas(16) float x[4]{}, y[4]{};
    const bool visible=GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(position,
        reinterpret_cast<Any>(x),reinterpret_cast<Any>(y));
    return {x[0],y[0],visible};
}

// A span uses screen-distance fractions for even sampling. Convert back to
// world distance with perspective correction for obstruction tests.
struct Span {
    Point a{}, b{};
    Vector3 from{},to{};
    float nearA=8.f,nearB=8.f,drop=0.f;
    float sag=.004f, drift=0.f;
    float metres=0.f, clippedStart=0.f, clippedEnd=0.f;
    float radius=bandRadius;
    bool fittingA=true, fittingB=true;
    unsigned hidden=0;
    static constexpr unsigned stations=9;
    struct Obstruction {
        Vector3 eye{}, target{}, origin{};
        Entity id{};
        unsigned checked=0;

        bool moved(unsigned now) {
            if (!id.valid() || now-checked<250) return false;
            checked=now;
            if (!exists(id)) return true;
            const auto position=ENTITY::GET_ENTITY_COORDS(id,FALSE);
            return !inWorld(position) || length(position-origin)>.45f;
        }
    };
    unsigned sampled=0;
    std::array<Obstruction,stations> blockedAt{};
    bool visible() const { return a.inside() && b.inside(); }
    bool nearSight() const {
        // Even at extreme depth ratios the projected sag factor is below 2.
        const auto straddles=[](float first,float last,float margin) {
            return std::min(first,last)<=.5f+margin && std::max(first,last)>=.5f-margin;
        };
        const float margin=cutRadius+.5f*std::max(width(0),width(1));
        return visible() && straddles(a.x,b.x,margin/screenAspect+2*std::abs(drift))
            && straddles(a.y,b.y,margin+2*std::abs(sag));
    }
    float fraction(float t) const {
        return t*nearA/((1-t)*nearB+t*nearA);
    }
    float screenFraction(float u) const {
        return u*nearB/((1-u)*nearA+u*nearB);
    }
    float depth(float t) const { return nearA+(nearB-nearA)*fraction(t); }
    float width(float t) const {
        return std::clamp(2.f*radius/std::max(.1f,depth(t)),.0016f,.05f);
    }
    Vector3 world(float t) const {
        const float u=fraction(t);
        auto p=from+(to-from)*u;
        p.z-=4*u*(1-u)*drop;
        return p;
    }
    Point point(float t) const {
        // The same vertical displacement projects farther at the near end.
        const float k=2*t*(1-t)*(nearA+nearB)/((1-t)*nearB+t*nearA);
        return {a.x+(b.x-a.x)*t+drift*k,a.y+(b.y-a.y)*t+sag*k};
    }
    bool covered(float t) const {
        return hidden & (1u<<unsigned(t*(stations-1)+.5f));
    }

    template<class Project>
    void clip(Vector3 start,Vector3 end,Project screen,float sagDepth=0.f) {
        fittingA=a.inside();
        fittingB=b.inside();
        from=start;
        to=end;
        drop=sagDepth;
        if (visible()) return;
        Band curve;
        curve.a=start;
        curve.b=end;
        curve.drop=sagDepth;
        float inside=0.f;
        Point anchor=a;
        if (!a.inside()) {
            inside=1.f;
            anchor=b;
            if (!b.inside()) {
                for (float t : {.5f,.25f,.75f,.125f,.875f}) {
                    inside=t;
                    anchor=screen(curve.point(t));
                    if (anchor.inside()) break;
                }
                if (!anchor.inside()) return;
            }
        }
        const auto limit=[&](float& outside) {
            float in=inside,out=outside;
            Point edge=anchor;
            for (int i=0;i<9;++i) {
                const auto mid=(out+in)*.5f;
                const auto p=screen(curve.point(mid));
                if (p.inside()) { edge=p; in=mid; }
                else out=mid;
            }
            outside=in;
            return edge;
        };
        float lo=0.f,hi=1.f;
        if (!a.inside()) a=limit(lo);
        if (!b.inside()) b=limit(hi);
        from=curve.point(lo);
        to=curve.point(hi);
        // Restrict the original parabola to the visible interval.
        // The screen edge is not a new anchor at the original height.
        drop=sagDepth*(hi-lo)*(hi-lo);
    }

    void update(Point start,Point end,Vector3 first,Vector3 last,const View& view,float stretch,
                bool taut=false,unsigned now=0) {
        sampled=now;
        a=start;
        b=end;
        if (!a.inside() && !b.inside() && view.depth(first)<=0 && view.depth(last)<=0) {
            hidden=0;
            return;
        }
        const Band band(first,last,stretch,taut);
        radius=band.radius;
        clip(first,last,project,band.drop);
        if (!visible()) { hidden=0; return; }
        nearA=std::max(.1f,view.depth(from));
        nearB=std::max(.1f,view.depth(to));
        // A slack cable droops under its own weight. A taut line straightens.
        metres=length(to-from);
        clippedStart=length(first-from);
        clippedEnd=length(last-to);
        const auto mid=drop>0 ? project(world(.5f)) : Point{0,0,false};
        sag=mid.inside() ? std::clamp(mid.y-.5f*(a.y+b.y),-.09f,.09f) : 0.f;
        drift=mid.inside() ? std::clamp(mid.x-.5f*(a.x+b.x),-.05f,.05f) : 0.f;
        // A station is screen-relative. After a turn or a moving endpoint
        // it can represent a completely different piece of the cable.
        for (unsigned i=0;hidden && i<stations;++i) {
            if (!(hidden & (1u<<i))) continue;
            const auto eye=view.eye-blockedAt[i].eye;
            const auto shift=world(float(i)/(stations-1))-blockedAt[i].target;
            if (dot(eye,eye)>.25f || dot(shift,shift)>.25f || blockedAt[i].moved(now))
                hidden&=~(1u<<i);
        }
    }

    void checkOcclusion(Ped player,const View& view,unsigned index,Entity aId={},Entity bId={}) {
        const auto p=world(float(index)/(stations-1));
        const auto hit=trace(player,view.eye,p);
        if (hit.status!=2) return;
        const bool socket=hit.id.valid() && ((fittingA && index==0 && hit.id==aId) ||
            (fittingB && index+1==stations && hit.id==bId));
        const bool blocked=!socket && hit.hit[0] && inWorld(hit.point) &&
            length(hit.point-view.eye)+.15f<length(p-view.eye);
        if (blocked) {
            auto& obstruction=blockedAt[index];
            obstruction={view.eye,p};
            // A passing car can hide a static span for a single frame.
            // Do not wait for a whole network sweep once it moves away.
            if (exists(hit.id) && (ENTITY::IS_ENTITY_A_VEHICLE(hit.id) || ENTITY::IS_ENTITY_A_PED(hit.id))) {
                obstruction.id=hit.id;
                obstruction.origin=ENTITY::GET_ENTITY_COORDS(hit.id,FALSE);
                obstruction.checked=sampled;
            }
            hidden|=1u<<index;
        } else hidden&=~(1u<<index);
    }
};

// Endpoints and centre first, then fill in the remaining gaps.
inline unsigned station(unsigned sample) {
    constexpr unsigned order[]={0,8,4,2,6,1,7,3,5};
    static_assert(sizeof(order)/sizeof(*order)==Span::stations);
    return order[sample%Span::stations];
}

// Keep the Wine layered window at a constant size. Resizing it to chase
// endpoints can briefly present a solid white rectangle in Gamescope.
// The script stays active through the wheel, respawn and weapon grants.
inline void keepCableSurface() {
    if (getGameVersion()!=1794606036u || !gameStoryKnown()) return;
    for (;;) {
        drawRect(0.f,0.f,.0003f,.0005f,0x00000001);
        drawRect(.9997f,.9995f,.0003f,.0005f,0x00000001);
        WAIT(0);
    }
}

// Paint and hit-test exactly the same visible parts. Subdivide in screen
// space so a long line cannot jump over the player in one step.
template<class Visit>
inline void cableSegments(const Span& line,const PlayerMask& mask,Visit visit) {
    if (!line.visible()) return;
    const float span=std::hypot((line.b.x-line.a.x)*screenAspect,line.b.y-line.a.y)
        +2*std::hypot(line.drift*screenAspect,line.sag);
    if (span<.0008f) return;
    const int steps=std::clamp(int(1+span*52),16,112);
    auto previous=line.a;
    bool wasHidden=mask.hides(line.from,line.radius);
    for (int i=1;i<=steps;++i) {
        const float t=float(i)/steps,mid=(i-.5f)/steps;
        const Point next=i==steps ? line.b : line.point(t);
        const bool masked=mask.hides(line.world(t),line.radius);
        const float start=float(i-1)/steps;
        if (!line.covered(mid) && previous.inside() && next.inside()) {
            if (!wasHidden && !masked) visit(previous,next,start,t);
            else if (wasHidden!=masked) {
                // Refine the silhouette edge rather than losing a whole
                // segment when a shoulder covers just the tip of it.
                float clear=masked ? start : t,blocked=masked ? t : start;
                for (int j=0;j<5;++j) {
                    const float u=.5f*(clear+blocked);
                    if (mask.hides(line.world(u),line.radius)) blocked=u;
                    else clear=u;
                }
                const auto edge=line.point(clear);
                if (edge.inside()) {
                    if (masked && start<clear) visit(previous,edge,start,clear);
                    if (!masked && clear<t) visit(edge,next,clear,t);
                }
            }
        }
        previous=next;
        wasHidden=masked;
    }
}

inline float cableDistance(const Span& line,const PlayerMask& mask,
                           float depthLimit=std::numeric_limits<float>::infinity(),
                           float* nearestDepth=nullptr) {
    float nearest=std::numeric_limits<float>::infinity();
    float depth=nearest;
    cableSegments(line,mask,[&](Point a,Point b,float start,float end) {
        const float x=(a.x-.5f)*screenAspect, y=a.y-.5f;
        const float dx=(b.x-a.x)*screenAspect, dy=b.y-a.y;
        const float squared=dx*dx+dy*dy;
        const float t=squared>0.f ? std::clamp(-(x*dx+y*dy)/squared,0.f,1.f) : 0.f;
        const auto z=line.depth(start+t*(end-start));
        if (z>depthLimit) return;
        const float u=x+t*dx, v=y+t*dy;
        const float edge=std::max(0.f,std::hypot(u,v)-.5f*line.width(start+t*(end-start)));
        if (edge*edge<nearest || (edge*edge==nearest && z<depth)) {
            nearest=edge*edge;
            depth=z;
        }
    });
    if (nearestDepth) *nearestDepth=depth;
    return std::sqrt(nearest);
}

}
