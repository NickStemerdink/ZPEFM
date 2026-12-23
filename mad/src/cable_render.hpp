#pragma once
#include "cable.hpp"

namespace zpefm::mad {

// Read once per view, never per strand. The projected cable cannot sample
// scene lighting, so soften its contrast and warm colours after sunset.
inline float daylight() {
    const int h=CLOCK::GET_CLOCK_HOURS(), m=CLOCK::GET_CLOCK_MINUTES();
    if (h<0 || h>23 || m<0 || m>59) return 1.f;
    const float hour=h+m/60.f;
    return std::clamp(std::min(hour-5.f,20.f-hour)/2.f,0.f,1.f);
}

inline unsigned lit(unsigned rgb,float sun,unsigned opacity=255) {
    const auto channel=[&](int bit,float shade) {
        return unsigned(((rgb>>bit)&255)*(shade+(1.f-shade)*sun));
    };
    return channel(16,.40f)<<24 | channel(8,.46f)<<16 | channel(0,.60f)<<8 | opacity;
}

// One continuous, perspective-correct strip per visible run. The software
// backend clips polygons to the viewport. Let it crop the edges of a thick
// band too, or clamping a vertex would flatten an entire diagonal strip.
struct RubberStrip {
    struct Section { Point p; float dx,dy; };
    // At most sixteen subdivisions plus four sections at each rounded join.
    static constexpr unsigned capacity=17+4+4;
    static_assert(2*capacity<=64);
    std::array<Section,capacity> edge{};
    unsigned count=0;

    RubberStrip(const Span& line,float start,float end,float tolerance) {
        const float dx=(line.b.x-line.a.x)*screenAspect, dy=line.b.y-line.a.y;
        // The highlight belongs to the top (or left for a vertical band),
        // regardless of the order in which the two anchors were placed.
        const float light=(std::abs(dx)>.2f*std::abs(dy) ? dx : -dy)<0 ? -1.f : 1.f;
        const auto append=[&](float t,float cap=0.f) {
            const Point a=line.point(std::max(0.f,t-.001f)),b=line.point(std::min(1.f,t+.001f));
            const float x=(b.x-a.x)*screenAspect,y=b.y-a.y;
            const float k=line.width(t)/std::max(.0000001f,std::hypot(x,y));
            Point p=line.point(t);
            p.x+=cap*k*x/screenAspect;
            p.y+=cap*k*y;
            const float normal=k*light*std::sqrt(1.f-4.f*cap*cap);
            edge[count++]={p,normal*y/screenAspect,-normal*x};
        };
        // At a bend both halves overlap a little to keep a sharp turn
        // closed. Never extend across an occluded run or a cropped end.
        if (!line.fittingA && !line.clippedStart && start==0.f)
            for (float cap : {-.50f,-.462f,-.354f,-.191f}) append(start,cap);
        append(start);
        const auto split=[&](auto& self,float a,float b,unsigned depth)->void {
            if (depth) {
                const float m=.5f*(a+b);
                const auto p=line.point(a),q=line.point(b),mid=line.point(m);
                if (std::abs(mid.x-.5f*(p.x+q.x))*screenAspect>tolerance ||
                    std::abs(mid.y-.5f*(p.y+q.y))>tolerance ||
                    std::abs(line.width(m)-.5f*(line.width(a)+line.width(b)))>tolerance) {
                    self(self,a,m,depth-1);
                    self(self,m,b,depth-1);
                    return;
                }
            }
            append(b);
        };
        split(split,start,end,4);
        if (!line.fittingB && !line.clippedEnd && end==1.f)
            for (float cap : {.191f,.354f,.462f,.50f}) append(end,cap);
    }

    // Distances from the centreline are fractions of the local diameter.
    void coat(float low,float high,unsigned color) const {
        float points[4*capacity];
        for (unsigned i=0;i<count;++i) {
            const auto& v=edge[i];
            const unsigned j=2*count-1-i;
            points[2*i]=v.p.x+low*v.dx;
            points[2*i+1]=v.p.y+low*v.dy;
            points[2*j]=v.p.x+high*v.dx;
            points[2*j+1]=v.p.y+high*v.dy;
        }
        drawPoly(points,int(2*count),color);
    }
};

// A short moulded rubber collar with a muted gold mark at the active end.
// Measure from the real socket so a cropped edge never gains a new collar.
inline void fitting(const Span& line,float start,float end,bool atEnd,float sun,bool active) {
    if (line.metres<.65f || (atEnd ? !line.fittingB : !line.fittingA)) return;
    const auto at=[&](float metres) {
        const float u=metres/line.metres;
        return line.screenFraction(atEnd ? 1.f-u : u);
    };
    constexpr float collarLength=.15f;
    if (atEnd ? end<at(collarLength) : start>at(collarLength)) return;
    const auto part=[&](float from,float to,auto paint) {
        const float lo=std::max(start,at(atEnd ? to : from));
        const float hi=std::min(end,at(atEnd ? from : to));
        if (hi>lo) paint(RubberStrip(line,lo,hi,.0005f));
    };
    part(0.f,collarLength,[&](const RubberStrip& collar) {
        collar.coat(-.54f,.54f,lit(0x181B1E,sun));
        collar.coat(-.33f,.49f,lit(0x25292D,sun));
        collar.coat(-.08f,.40f,lit(0x313539,sun));
    });
    if (active) part(.055f,.089f,[&](const RubberStrip& mark) {
        mark.coat(-.54f,.54f,lit(0x7C5C34,sun));
        mark.coat(-.32f,.48f,lit(0xB28A4D,sun));
        mark.coat(-.05f,.37f,lit(0xD5AF68,sun));
    });
}

inline void drawCable(const Span& line,float /*stretch*/,const PlayerMask& mask,float sun=1.f,
                      bool selected=false,bool activeA=false,bool activeB=false,size_t showing=1) {
    if (!line.visible() || line.hidden==(1u<<Span::stations)-1) return;
    const bool fine=selected || showing<=6;
    const bool simple=!selected && showing>=20;
    const auto paint=[&](float start,float end) {
        const RubberStrip shell(line,start,end,fine ? .0002f : .0009f);
        const float diameter=std::max(line.width(start),line.width(end));
        const auto coat=[&](float low,float high,unsigned normal,unsigned focus) {
            shell.coat(low,high,lit(selected ? focus : normal,sun));
        };
        // A broad, low-contrast roll of light keeps the charcoal rubber
        // matte. Lighten the entire cross-section for the cut preview.
        const bool close=fine && diameter>.021f;
        coat(-.50f,.50f,0x202326,0x4D5256);
        if (!simple && diameter>.006f) coat(-.41f,.48f,0x292D31,0x6A7075);
        if (close) coat(-.36f,.47f,0x2E3236,0x7C8388);
        if (fine && diameter>.010f) coat(-.31f,.46f,0x33373B,0x8C9398);
        coat(-.24f,.45f,0x383C40,0x9CA3A8);
        if (!simple && diameter>.005f) coat(-.15f,.44f,0x3D4145,0xA7AEB3);
        if (close) coat(-.07f,.42f,0x404448,0xAFB6BB);
        coat(.02f,.40f,0x43474B,0xB8BFC4);
        if (fine && diameter>.012f) coat(.10f,.35f,0x474B4F,0xC0C7CC);
        if (fine || activeA) fitting(line,start,end,false,sun,activeA);
        if (fine || activeB) fitting(line,start,end,true,sun,activeB);
    };

    // Do not join spans across scenery, the player or an occluded fitting.
    float start=0,end=0;
    cableSegments(line,mask,[&](Point,Point,float t0,float t1) {
        if (end>start && end!=t0) paint(start,end);
        if (end!=t0 || end==start) start=t0;
        end=t1;
    });
    if (end>start) paint(start,end);
}

inline constexpr unsigned neutral=0xF3F3EBFF, movable=0xFF997DFF, fixed=0x9CCFF4FF,
                          locked=0xFFD180FF, cutting=0x89E3BBFF, missed=0xF15F50FF;

inline void sight(unsigned color) {
    // One small aim dot. Flat-ended lines also work on the software backend.
    const auto row=[](float y,float radius,float height,unsigned ink) {
        drawLine(.5f-radius/screenAspect,.5f+y,.5f+radius/screenAspect,.5f+y,height,ink);
    };
    for (float dy : {-1.f,1.f}) row(dy*.0029f,.0025f,.002f,0x101010D0);
    row(0,.0039f,.004f,0x101010D0);
    for (float dy : {-1.f,1.f}) row(dy*.002f,.0018f,.00135f,color);
    row(0,.0027f,.003f,color);
}
}
