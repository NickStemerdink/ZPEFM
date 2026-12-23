#pragma once
#include <cstdint>

// All vectors use the current camera basis. No game handles cross the render boundary.
struct PulseFrame {
    float center[3]{}, radius=0;
    float axis[3]{}, power=0;
    float vertical[3]{}, brightness=0;
};
static_assert(sizeof(PulseFrame)==48);
using PulseSubmit=void (*)(const PulseFrame*,uint32_t);
