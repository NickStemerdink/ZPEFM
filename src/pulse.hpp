#pragma once
#include "scene_camera.hpp"
#include "pulse_api.hpp"
#include "pulse_motion.hpp"
#include <cstring>

namespace zpefm::pulse {
constexpr unsigned sections=3, hitsPerSection=16, marksPerSection=32;
constexpr int capacity=384;
constexpr unsigned maxChecks=96;
constexpr unsigned maxProbes=6;

#ifndef _WIN32
inline PulseFrame lastFrame{};
#endif
inline void publish(const PulseFrame& frame) {
#ifdef _WIN32
    auto module=GetModuleHandleW(L"Z:\\probe\\amd_fidelityfx_loader_dx12.dll");
    if (!module) return;
    auto address=GetProcAddress(module,"SubmitZpefmPulseV1");
    PulseSubmit submit=nullptr;
    static_assert(sizeof(address)==sizeof(submit));
    std::memcpy(&submit,&address,sizeof(address));
    if (submit) submit(&frame,sizeof(frame));
#else
    lastFrame=frame;
#endif
}

// Two pairs of curved wavefronts distinguish a wide shot from the normal
// three-jaw sight without adding labels or changing the window bounds.
inline void sight(bool traveling,bool charging,unsigned elapsed) {
    constexpr float aspect=9.f/16.f;
    const unsigned color=traveling ? 0x9CAFB8CCu : charging ? 0xFFC162FFu : 0x62F1F4FFu;
    const float t=charging && elapsed>holdDelayMs
        ? std::min(1.f,(elapsed-holdDelayMs)/float(fullChargeMs)) : 0.f;
    for (float side:{-1.f,1.f}) for (float r:{.019f,.029f}) {
        const float radius=r+t*.006f;
        const auto x=[&](float v) { return .5f+side*aspect*radius*(1.f-.32f*v*v); };
        const auto y=[&](float v) { return .5f+radius*.73f*v; };
        for (int i=-2;i<2;++i) {
            const float a=i*.5f,b=a+.5f;
            drawLine(x(a),y(a),x(b),y(b),.0042f,0x06121BD9u);
            drawLine(x(a),y(a),x(b),y(b),.0021f,color);
        }
    }
    drawRect(.5f-.003f*aspect,.497f,.006f*aspect,.006f,0x06121BD9u);
    drawRect(.5f-.0016f*aspect,.4984f,.0032f*aspect,.0032f,0xF5FAFFFFu);
}

struct Pool {
    Entity ids[capacity]{};
    int used=0, index=0;
};

struct Wave {
    // Lives outside the ViceHook script stack. Only the script touches these handles.
    Pool pools[3];
    struct Mark { Entity id; uint64_t key; float priority, revisit; bool done; };
    struct Section {
        Mark marks[marksPerSection]{};
        unsigned used=0, contacts=0;
    } street[sections];
    unsigned started=0, hits=0, count=0, fetched=0, cursor=0;
    Vector3 origin{}, axis{};
    float power=0, radius=0;
    bool live=false, published=false;

    void clear() {
        if (published) publish({});
        published=live=false;
    }
    void start(const View& view,float gain,unsigned now) {
        clear();
        origin=view.player+Vector3{0,0,.35f};
        axis=view.aim*(1.f/length(view.aim));
        started=now;
        power=gain;
        radius=0;
        hits=count=fetched=cursor=0;
        for (auto& section:street) section.used=section.contacts=0;
        for (auto& pool:pools) pool.index=pool.used=0;
        live=true;
        log("ZPEFM pulse | directed power %.2f",power);
    }
    void draw(const View& view) {
        SceneCamera cam{};
        if (!cam.sample(view) || radius<.05f) {
            if (published) publish({});
            published=false;
            return;
        }
        cam.calibrate();
        PulseFrame f{};
        cam.transform(origin,f.center);
        f.axis[0]=dot(axis,cam.right);
        f.axis[1]=dot(axis,cam.up);
        f.axis[2]=dot(axis,view.aim);
        f.vertical[0]=cam.right.z;
        f.vertical[1]=cam.up.z;
        f.vertical[2]=view.aim.z;
        f.radius=radius;
        f.power=power;
        const float time=CLOCK::GET_CLOCK_HOURS()+CLOCK::GET_CLOCK_MINUTES()/60.f;
        const float sun=std::clamp(std::min(time-5.f,20.f-time)*.5f,0.f,1.f);
        f.brightness=2.f+46.f*sun*sun;
        publish(f);
        published=true;
    }
    Section& sectionAt(float distance) {
        return street[std::min(sections-1,unsigned(distance*(sections/reach)))];
    }
    // Reserve room along the entire path. When crowded, favour the aim line
    // and moving traffic over the order of the game's entity pools.
    void remember(Entity id,float distance,float priority) {
        for (const auto& section:street)
            for (unsigned j=0;j<section.used;++j)
                if (section.marks[j].id==id) return;
        auto& section=sectionAt(distance);
        unsigned slot=section.used;
        if (slot==marksPerSection) {
            for (unsigned j=0;j<section.used;++j) {
                const auto& m=section.marks[j];
                if (!m.done && m.priority<priority &&
                    (slot==marksPerSection || m.priority<section.marks[slot].priority)) slot=j;
            }
            if (slot==marksPerSection) return;
        }
        const auto key=model(id);
        if (!key) return;
        if (slot==section.used) { ++section.used; ++count; }
        section.marks[slot]={id,key,priority,radius+(distance-radius)*.5f,false};
    }
    void scan(Ped ped) {
        // The helper copies the entire pool even with a small output buffer.
        // Query each kind only once per pulse, on three separate script frames.
        if (fetched<3) {
            constexpr int kinds[]={VH_WORLD_PEDS,VH_WORLD_VEHICLES,VH_WORLD_OBJECTS};
            auto& pool=pools[fetched];
            const int n=worldGetAll(kinds[fetched],pool.ids,capacity);
            if (n<0 || n>capacity) log("ZPEFM pulse | pool %u reported %d",fetched,n);
            pool.used=std::clamp(n,0,capacity);
            ++fetched;
        }
        for (unsigned i=0;i<maxChecks;++i) {
            unsigned tries=0;
            while (tries<3 && pools[cursor].index>=pools[cursor].used) {
                cursor=(cursor+1)%3;
                ++tries;
            }
            if (tries==3) break;
            const bool objectPool=cursor==2;
            auto& pool=pools[cursor];
            cursor=(cursor+1)%3;
            const auto id=pool.ids[pool.index++];
            if (id==ped || !exists(id)) continue;
            const auto at=ENTITY::GET_ENTITY_COORDS(id,FALSE);
            const auto offset=at-origin;
            const float distance=length(offset);
            if (!inWorld(at) || distance>reach+9.f || dot(offset,axis)<cone*distance-6.f) continue;
            if (objectPool && ENTITY::IS_ENTITY_STATIC(id)) continue;
            remember(id,distance,dot(offset,axis)/std::max(.5f,distance)+(objectPool ? 0.f : .1f));
        }
    }
    template<class Flights>
    void impact(Ped ped,Entity held,Flights& flights,unsigned now,float previous) {
        unsigned probes=0;
        for (auto& section:street) for (unsigned i=0;i<section.used;++i) {
            if (probes==maxProbes) return;
            auto& m=section.marks[i];
            if (m.done) continue;
            if (m.id==held) { m.done=true; continue; }
            if (radius<m.revisit) continue;
            if (!exists(m.id)) { m.done=true; continue; }
            const auto at=ENTITY::GET_ENTITY_COORDS(m.id,FALSE);
            const auto distance=length(at-origin);
            if (!inWorld(at)) { m.done=true; continue; }
            // Recheck halfway to a distant target, even if it is driving
            // towards the wave. Nearby targets get checked every frame.
            if (distance>radius) { m.revisit=radius+(distance-radius)*.5f; continue; }
            m.done=true;
            if (distance<.5f || distance>reach || distance<std::min(previous,radius-3.5f) ||
                dot(at-origin,axis)<cone*distance) continue;
            auto& contacts=sectionAt(distance).contacts;
            if (contacts>=hitsPerSection) continue;
            // Keep the original firing direction even when the camera is turned mid-flight.
            auto target=candidate(m.id,ped,{origin,origin-axis,axis},reach);
            // A wide shot must not disturb a seat constraint or claim a
            // mission vehicle reserved for explicit, direct selections.
            if (!target.id.valid() || target.key!=m.key || target.seat ||
                (target.actor() && PED::IS_PED_USING_ANY_SCENARIO(target.id,FALSE)) ||
                (target.kind==Kind::object && ENTITY::IS_ENTITY_STATIC(target.id))) continue;
            ++probes;
            const auto h=trace(ped,origin,at);
            if (h.status!=2 || (h.hit[0] && h.id!=m.id)) continue;
            if (!target.activate()) continue;
            flights.launch(target,launchVelocity(axis,power,at-origin,distance,target.car()),now);
            ++contacts;
            ++hits;
        }
    }
    template<class Flights>
    void tick(Ped ped,const View& view,Entity held,Flights& flights,unsigned now) {
        if (!live) return;
        const unsigned age=now-started;
        const float previous=radius;
        radius=age<=windup ? 0.f : (age-windup)*(.001f*speed);
        if (previous<=reach && hits<sections*hitsPerSection) {
            scan(ped);
            if (radius>0) impact(ped,held,flights,now,previous);
        }
        if (radius>=fadeEnd) {
            log("ZPEFM pulse | contacts %u, candidates %u",hits,count);
            clear();
            return;
        }
        draw(view);
    }
};
}
