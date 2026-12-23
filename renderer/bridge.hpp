#pragma once
#include <windows.h>
#include <cstring>

// A single camera-space capsule. Only the optional demo knows the name
// of the renderer mounted by its private launcher.
struct ProbeFrame {
    float a[3];
    float radius;
    float b[3];
    float mode;
    float brightness;
};
static_assert(sizeof(ProbeFrame)==36);

inline void sendProbe(const ProbeFrame& frame) {
    using Submit=void (*)(const ProbeFrame*);
    auto module=GetModuleHandleW(L"Z:\\probe\\amd_fidelityfx_loader_dx12.dll");
    if (!module) return;
    auto function=GetProcAddress(module,"SubmitTube");
    Submit submit=nullptr;
    static_assert(sizeof(submit)==sizeof(function));
    std::memcpy(&submit,&function,sizeof(function));
    if (submit) submit(&frame);
}
