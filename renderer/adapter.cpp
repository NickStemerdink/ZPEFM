// Shared MAD and ZPEFM renderer for Vodka. All five runtime
// calls delegate to the unmodified AMD provider in the read-only FSR mount.
#include "renderer.hpp"
#include "bridge.hpp"
#include "pulse_api.hpp"
#include "depth_api.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {
struct Header { uint64_t kind; Header* next; };
struct Create { Header header; uint32_t flags; UINT render[2],upscale[2]; void* message; };
struct Resource { ID3D12Resource* resource; uint32_t description[8],state; };
struct Dispatch {
    Header header;
    ID3D12GraphicsCommandList* list;
    Resource inputs[7];
    float jitter[2],vectors[2];
    UINT render[2],upscale[2];
    uint8_t sharpen;
    float sharpness,frameMs,preExposure;
    uint8_t reset;
    float planes[2],fov,metres;
    UINT flags;
};
static_assert(sizeof(Create)==0x30 && sizeof(Resource)==0x30 && sizeof(Dispatch)==0x1b0);
static_assert(offsetof(Dispatch,jitter)==0x168 && offsetof(Dispatch,sharpness)==0x18c &&
              offsetof(Dispatch,reset)==0x198 && offsetof(Dispatch,planes)==0x19c);

template<typename T> T lookup(HMODULE module,const char* name) {
    auto entry=GetProcAddress(module,name);
    T result=nullptr;
    static_assert(sizeof(entry)==sizeof(result));
    std::memcpy(&result,&entry,sizeof(result));
    return result;
}
struct Provider {
    uint32_t (*create)(void**,Header*,const void*)=nullptr;
    uint32_t (*destroy)(void**,const void*)=nullptr;
    uint32_t (*configure)(void**,const Header*)=nullptr;
    uint32_t (*query)(void**,Header*)=nullptr;
    uint32_t (*dispatch)(void**,const Header*)=nullptr;
    bool valid=false;
    Provider() {
        const wchar_t path[]=L"Z:\\fsr\\amd_fidelityfx_loader_dx12.dll";
        auto module=LoadLibraryExW(path,nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
        wchar_t actual[MAX_PATH]{};
        if (!module || !GetModuleFileNameW(module,actual,MAX_PATH) ||
            _wcsicmp(actual,path)!=0 || GetProcAddress(module,"SubmitTube")) {
            std::fprintf(stderr,"[DepthProbe] Cannot resolve the original AMD loader (%lu)\n",GetLastError());
            return;
        }
        create=lookup<decltype(create)>(module,"ffxCreateContext");
        destroy=lookup<decltype(destroy)>(module,"ffxDestroyContext");
        configure=lookup<decltype(configure)>(module,"ffxConfigure");
        query=lookup<decltype(query)>(module,"ffxQuery");
        dispatch=lookup<decltype(dispatch)>(module,"ffxDispatch");
        valid=create && destroy && configure && query && dispatch;
        std::fprintf(stderr,"[DepthProbe] AMD provider ready=%d\n",valid);
    }
};
Provider& provider() { static Provider api; return api; }

SRWLOCK frameLock=SRWLOCK_INIT;
ProbeFrame pending{};
PulseFrame pulse{};
ULONGLONG pulseAt=0;
ULONGLONG updated=0;
mad_depth::Piece submitted[mad_depth::capacity]{};
unsigned publishedCount=0;
ULONGLONG publishedAt=0;
std::atomic<ULONGLONG> lastUpscale{0};
// Only the owner of contextLock touches this scratch space. Command
// recording copies all constants inline, without an upload-ring lifetime.
float batch[mad_depth::capacity][bandConstants]{};
bool failed=false,loggedBatch=false;
SRWLOCK contextLock=SRWLOCK_INIT;
struct ContextGuard {
    ContextGuard() { AcquireSRWLockExclusive(&contextLock); }
    ~ContextGuard() { ReleaseSRWLockExclusive(&contextLock); }
};
void* active=nullptr;
uint32_t flags=0;
bool reported=false;
int lastMode=-1;
void paint(const Dispatch& d) {
    auto& depth=d.inputs[1];
    auto& out=d.inputs[6];
    if (!d.list || !depth.resource || !out.resource) return;
    auto z=depth.resource->GetDesc(),o=out.resource->GetDesc();
    if (!reported) {
        std::fprintf(stderr,"[DepthProbe] depth %llux%u fmt=%u state=%x flags=%x output %llux%u fmt=%u state=%x flags=%x render=%ux%u upscale=%ux%u planes=%g,%g fov=%g units=%g exposure=%g\n",
            z.Width,z.Height,unsigned(z.Format),depth.state,unsigned(z.Flags),o.Width,o.Height,unsigned(o.Format),out.state,unsigned(o.Flags),
            d.render[0],d.render[1],d.upscale[0],d.upscale[1],d.planes[0],d.planes[1],d.fov,d.metres,d.preExposure);
        reported=true;
    }
    if (!(depth.state&4) || out.state!=2 || !d.render[0] || !d.render[1] ||
        d.render[0]>z.Width || d.render[1]>z.Height || failed) return;
    AcquireSRWLockShared(&frameLock);
    const auto now=GetTickCount64();
    const auto frame=pending;
    const auto wave=pulse;
    const bool live=wave.radius>0.f && now-pulseAt<=150;
    const bool diagnostic=frame.radius>0 && now-updated<=250;
    const unsigned count=!diagnostic && now-publishedAt<=250 ? publishedCount : 0;
    for (unsigned i=0;i<count;++i) {
        const auto& piece=submitted[i];
        auto& dst=batch[i];
        std::memcpy(dst,piece.a,sizeof(piece.a));
        dst[3]=piece.radius;
        std::memcpy(dst+4,piece.b,sizeof(piece.b));
        dst[7]=0;
        dst[20]=(flags&1) ? piece.brightness : 1.f;
        dst[21]=float(piece.style);
        std::memcpy(dst+24,piece.worldUp,sizeof(piece.worldUp));
    }
    ReleaseSRWLockShared(&frameLock);
    lastUpscale.store(now);
    if (!diagnostic && !count && !live) return;
    float c[bandConstants]{};
    static_assert(offsetof(ProbeFrame,brightness)==8*sizeof(float));
    std::memcpy(c,&frame,offsetof(ProbeFrame,brightness));
    c[12]=d.upscale[0] ? d.upscale[0] : o.Width;
    c[13]=d.upscale[1] ? d.upscale[1] : o.Height;
    if (!c[12] || !c[13]) return;
    const float fov=d.fov>3.142f ? d.fov*0.017453293f : d.fov;
    c[9]=std::tan(fov*.5f);
    c[8]=c[9]*c[12]/c[13];
    c[10]=std::min(d.planes[0],d.planes[1]);
    c[11]=std::max(d.planes[0],d.planes[1]);
    if (c[10]<=0) { c[10]=c[11]; c[11]=0; }
    if (!std::isfinite(c[11]) || (flags&16)) c[11]=0;
    c[14]=(flags&8) ? 1.f : 0.f;
    c[15]=.025f;
    c[16]=float(d.render[0])/z.Width;
    c[17]=float(d.render[1])/z.Height;
    c[18]=d.jitter[0]/z.Width;
    c[19]=d.jitter[1]/z.Height;
    if (live && !diagnostic) {
        float packet[bandConstants]{};
        std::copy(c+8,c+20,packet+8);
        std::copy_n(wave.center,3,packet);
        packet[3]=wave.radius;
        std::copy_n(wave.axis,3,packet+4);
        packet[7]=4.f;
        packet[20]=(flags&1) ? wave.brightness : 1.f;
        std::copy_n(wave.vertical,3,packet+24);
        packet[27]=wave.power;
        // The bands render last, preserving their silhouette and their own depth buffer.
        if (!drawProbe(d.list,depth.resource,out.resource,packet)) {
            static bool warned=false;
            if (!warned) std::fprintf(stderr,"[ZPEFM] Pulse rendering unavailable\n");
            warned=true;
        }
    }
    if (!diagnostic) {
        if (!count) return;
        for (unsigned i=0;i<count;++i) std::copy(c+8,c+20,batch[i]+8);
        if (!drawBands(d.list,depth.resource,out.resource,batch,count)) {
            std::fprintf(stderr,"[MAD] Depth rendering unavailable, returning to projected cables\n");
            failed=true;
            lastUpscale.store(0);
        } else if (!loggedBatch) {
            std::fprintf(stderr,"[MAD] Rendered %u cable pieces with scene depth\n",count);
            loggedBatch=true;
        }
        return;
    }
    // The daylight HDR buffer contains scene light before tone mapping.
    c[20]=(flags&1) ? frame.brightness : 1.f;
    const bool drew=drawProbe(d.list,depth.resource,out.resource,c);
    int mode=drew ? int(frame.mode) : -2;
    if (mode!=lastMode) {
        std::fprintf(stderr,"[DepthProbe] draw=%d mode=%g eyeZ=%g,%g near=%g far=%g tanHalfY=%g\n",
                     drew,frame.mode,c[2],c[6],c[10],c[11],c[9]);
        lastMode=mode;
    }
}
}
#define EXPORT extern "C" __declspec(dllexport)
EXPORT uint32_t SubmitMadBandsV1(const mad_depth::Piece* pieces,uint32_t count,uint32_t stride) {
    if (stride!=sizeof(mad_depth::Piece) || count>mad_depth::capacity) return 0;
    const auto last=lastUpscale.load();
    const bool ready=last && GetTickCount64()-last<=250;
    if (!pieces) return ready && count==0;
    AcquireSRWLockExclusive(&frameLock);
    publishedCount=ready ? count : 0;
    if (publishedCount) std::memcpy(submitted,pieces,count*sizeof(*pieces));
    publishedAt=GetTickCount64();
    ReleaseSRWLockExclusive(&frameLock);
    return ready;
}

EXPORT void SubmitZpefmPulseV1(const PulseFrame* packet,uint32_t size) {
    if (!packet || size!=sizeof(PulseFrame)) return;
    AcquireSRWLockExclusive(&frameLock);
    pulse=*packet;
    pulseAt=GetTickCount64();
    ReleaseSRWLockExclusive(&frameLock);
}
EXPORT void SubmitTube(const ProbeFrame* frame) {
    if (!frame) return;
    AcquireSRWLockExclusive(&frameLock);
    pending=*frame;
    updated=GetTickCount64();
    ReleaseSRWLockExclusive(&frameLock);
}
EXPORT uint32_t ffxCreateContext(void** ctx,Header* h,const void* alloc) {
    auto& api=provider();
    const auto code=api.valid ? api.create(ctx,h,alloc) : 1u;
    if (!code && ctx && *ctx && h && h->kind==0x10000) {
        ContextGuard guard;
        if (!active) {
            active=*ctx;
            flags=reinterpret_cast<Create*>(h)->flags;
            std::fprintf(stderr,"[DepthProbe] Upscale context flags=%#x\n",flags);
        }
    }
    return code;
}
EXPORT uint32_t ffxDestroyContext(void** ctx,const void* alloc) {
    auto& api=provider();
    void* previous=ctx ? *ctx : nullptr;
    auto code=api.valid ? api.destroy(ctx,alloc) : 1u;
    if (!code && previous) {
        ContextGuard guard;
        if (previous==active) {
            lastUpscale.store(0);
            AcquireSRWLockExclusive(&frameLock);
            publishedCount=0;
            pending={};
            pulse={};
            ReleaseSRWLockExclusive(&frameLock);
            releaseProbe();
            active=nullptr;
            reported=loggedBatch=failed=false;
            lastMode=-1;
        }
    }
    return code;
}
EXPORT uint32_t ffxConfigure(void** ctx,const Header* h) {
    auto& api=provider();
    return api.valid ? api.configure(ctx,h) : 1u;
}
EXPORT uint32_t ffxQuery(void** ctx,Header* h) {
    auto& api=provider();
    return api.valid ? api.query(ctx,h) : 1u;
}
EXPORT uint32_t ffxDispatch(void** ctx,const Header* h) {
    auto& api=provider();
    const auto code=api.valid ? api.dispatch(ctx,h) : 1u;
    if (!code && ctx && *ctx && h && h->kind==0x10001) {
        ContextGuard guard;
        if (*ctx==active) paint(*reinterpret_cast<const Dispatch*>(h));
    }
    return code;
}
