#pragma once
#include <cstdint>

// A process-local, copy-only interface between the ASI and its optional
// renderer. No game handles, pointers or graphics resources cross frames.
namespace mad_depth {
constexpr unsigned capacity=256;
enum Style : uint32_t {
    plainStart=1, plainEnd=2, brassStart=4, brassEnd=8, selected=16
};
struct Piece {
    float a[3],radius;
    float b[3],brightness;
    uint32_t style;
    float worldUp[3];
};
static_assert(sizeof(Piece)==48);
// nullptr probes availability. A non-null pointer with zero pieces clears.
using Submit=uint32_t (*)(const Piece*,uint32_t,uint32_t);
}
