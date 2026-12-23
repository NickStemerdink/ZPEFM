#pragma once
#include "band.hpp"
#include "target.hpp"
#include <array>

namespace zpefm::mad {

// Each query checks a short, overlapping part of the actual band. A
// parked car at one end should not hide pedestrians on the other side.
struct Traffic {
    struct Pending {
        uint64_t serial=0;
        unsigned since=0;
        int handle=0;
        bool scout=false;
    };
    std::array<Pending,12> pending{};
    static constexpr unsigned budget=4;
    static constexpr float reach=.42f;

    struct Part { Vector3 a,b; };
    static Part section(const Band& band,unsigned sample) {
        const float distance=length(band.b-band.a);
        unsigned n=std::clamp(unsigned(std::ceil(distance/5.f)),2u,24u);
        const float overlap=std::min(.12f,.09f/distance);
        // A chord covering fraction u of a parabola misses its centre
        // by drop*u*u. Keep that error inside even a thin, slack band.
        while (n<24) {
            const float u=1.f/n+2.f*overlap;
            if (band.drop*u*u<=band.radius) break;
            ++n;
        }
        // Inspect the centre before the end posts. Alternate direction on
        // the next pass so a blocked half-section gets another chance.
        const unsigned part=(n/2+sample%n)%n;
        const float inset=std::min(.15f,.14f/distance);
        const auto a=band.point(std::max(inset,float(part)/n-overlap));
        const auto b=band.point(std::min(1.f-inset,float(part+1)/n+overlap));
        return ((sample/n)&1) ? Part{b,a} : Part{a,b};
    }

    template<class Cast>
    bool submit(uint64_t serial,unsigned now,const Band& band,unsigned sample,Cast cast) {
        for (auto& q : pending) if (!q.handle) {
            // Pair a contact test with a wider pass from the other end.
            // Raise only the wider query so it does not start in the road.
            // Its result can seed a track, never trigger a hit directly.
            const bool scout=sample%2;
            auto part=section(band,sample/2);
            if (scout) {
                std::swap(part.a,part.b);
                part.a.z+=reach;
                part.b.z+=reach;
            }
            const int handle=cast(part.a,part.b,band.radius+(scout ? reach : 0));
            if (!handle) return false;
            q={serial,now,handle,scout};
            return true;
        }
        return false;
    }

    template<class Read,class Consume>
    void collect(unsigned now,Read read,Consume consume) {
        for (auto& q : pending) if (q.handle) {
            const Hit hit=read(q.handle);
            const unsigned age=now-q.since;
            if (hit.status==1 && age<120) continue;
            if (age<=120 && hit.status==2 && hit.hit[0] && hit.id.valid() && inWorld(hit.point))
                consume(q.serial,hit,q.scout);
            q={};
        }
    }

    static int cast(Ped player,Vector3 a,Vector3 b,float radius) {
#ifdef _WIN32
        return SHAPETEST::START_SHAPE_TEST_CAPSULE(a,b,radius,-1,player,7);
#else
        (void)player; (void)a; (void)b; (void)radius;
        return 0;
#endif
    }

    static Hit read(int handle) {
        Hit result;
        result.status=SHAPETEST::GET_SHAPE_TEST_RESULT(handle,reinterpret_cast<Any>(result.hit),
            reinterpret_cast<Any>(&result.point),reinterpret_cast<Any>(&result.normal),
            reinterpret_cast<Any>(&result.id),FALSE);
        return result;
    }
};
}
