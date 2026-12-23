#pragma once
#include "cable.hpp"
#include "depth_api.hpp"
#include "tube_camera.hpp"
#include <cstring>

namespace zpefm::mad {

#ifndef _WIN32
inline mad_depth::Submit testRenderer=nullptr;
#endif

// Resolve only the provider which the private launcher already mounted.
// Standalone ASIs on other runtimes retain the projected cable fallback.
inline mad_depth::Submit depthSubmit() {
#ifdef _WIN32
    auto module=GetModuleHandleW(L"Z:\\probe\\amd_fidelityfx_loader_dx12.dll");
    if (!module) return nullptr;
    auto address=GetProcAddress(module,"SubmitMadBandsV1");
    mad_depth::Submit submit=nullptr;
    static_assert(sizeof(address)==sizeof(submit));
    std::memcpy(&submit,&address,sizeof(address));
    return submit;
#else
    return testRenderer;
#endif
}

struct CableBatch {
    mad_depth::Piece pieces[mad_depth::capacity]{};
    unsigned count=0;
    TubeCamera camera{};
    bool available=false,checked=false,published=false;

    bool begin(const View& view,mad_depth::Submit submit) {
        if (!submit) return false;
        if (checked) return available;
        checked=true;
        camera={};
        if (!submit(nullptr,0,sizeof(mad_depth::Piece)) || !camera.sample(view)) return false;
        camera.calibrate();
        return available=true;
    }

    // Subdivide the same parabola used for the collision tests. The
    // maximum deviation of n equal chords is drop/n^2. Never add a
    // fitting at a camera clip, internal joint or elastic contact.
    bool add(const Span& span,float sun,bool selected,bool activeA,bool activeB) {
        if (!available) return false;
        if (!span.visible() || !inWorld(span.from) || !inWorld(span.to) ||
            !(span.radius>0.f && span.radius<1.f) || !std::isfinite(span.drop)) return true;
        const unsigned n=unsigned(std::clamp(std::ceil(std::sqrt(std::max(0.f,span.drop)/.012f)),1.f,8.f));
        if (count+n>mad_depth::capacity) return false;
        Band curve;
        curve.a=span.from;
        curve.b=span.to;
        curve.drop=span.drop;
        Vector3 start=span.from;
        for (unsigned i=0;i<n;++i) {
            const auto end=curve.point(float(i+1)/n);
            if (length(end-start)>.001f) {
                auto& piece=pieces[count++];
                camera.transform(start,piece.a);
                camera.transform(end,piece.b);
                // Express world vertical in the camera basis so that the
                // broad face stays upright as the player looks up or down.
                piece.worldUp[0]=camera.right.z;
                piece.worldUp[1]=camera.up.z;
                piece.worldUp[2]=camera.view.aim.z;
                piece.radius=span.radius;
                piece.brightness=1.5f+46.5f*sun*sun;
                piece.style=selected ? uint32_t(mad_depth::selected) : 0u;
                if (i || !span.fittingA) piece.style|=mad_depth::plainStart;
                else if (activeA) piece.style|=mad_depth::brassStart;
                if (i+1<n || !span.fittingB) piece.style|=mad_depth::plainEnd;
                else if (activeB) piece.style|=mad_depth::brassEnd;
            }
            start=end;
        }
        return true;
    }

    void finish(mad_depth::Submit submit) {
        const bool sent=submit && (count || published) && submit(pieces,count,sizeof(mad_depth::Piece));
        const bool drawing=sent && count;
        if (drawing && !published) log("MAD | scene depth active, %u pieces",count);
        published=drawing;
        count=0;
        checked=available=false;
    }
};
inline CableBatch batch;

// Every path through tick publishes exactly once. Reset, pause, weapon
// wheel, the last cut and unload also retire the last visible frame.
struct DepthTick {
    ~DepthTick() {
        batch.finish(batch.count || batch.published ? depthSubmit() : nullptr);
    }
};
}
