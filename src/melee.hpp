#pragma once
#include <types.h>
#include <cstdint>
#include <cstring>

// One input owner sends MAD the same buttons and held entity on every frame.
namespace melee {
enum class Phase : uint32_t { reset, paused, holstered, wheel, items, equipped };
struct Frame {
    Ped player;
    Entity held;
    uint32_t now, wall;
    Phase phase;
    uint32_t grip, attack;
};
using Partner = BOOL (*)(const Frame*);
static_assert(sizeof(Frame)==52);

#ifdef ZPEFM_COMBINED
enum class Tool { none, gravity, cable };
void initialize(HMODULE module);
void shutdown();
void control(DWORD key,bool down);
void chooseTool(Tool tool);
bool showWheel(bool cable);
bool cableSelected();
bool tethered(Entity id,uint64_t key);
void launchFall(Entity id,uint64_t key,uint32_t now);
BOOL dispatch(const Frame* frame);
inline Partner partner() { return dispatch; }
#elif defined(_WIN32)
inline Partner partner() {
    // Look up an already loaded ASI only. Never load a plugin or keep a
    // function pointer across a yield, even while the owner grants a weapon.
    const auto module=GetModuleHandleW(L"MAD.asi");
    if (!module) return nullptr;
    auto address=GetProcAddress(module,"MadFrameV1");
    Partner tick=nullptr;
    static_assert(sizeof(tick)==sizeof(address));
    std::memcpy(&tick,&address,sizeof(tick));
    return tick;
}
#else
inline Partner testPartner=nullptr;
inline Partner partner() { return testPartner; }
#endif
}
