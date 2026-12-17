#include "wheel_detection.hpp"
#include <cstdio>

namespace {
using namespace zpefm;
struct Probe { int x,y; WheelPixel color; };
struct Wheel {
    int width, height;
    Probe points[9];

    constexpr WheelTile sample() const {
        return detectWheelTile(width,height,[&](int x,int y) {
            for (const auto& p : points) if (x==p.x && y==p.y) return p.color;
            return WheelPixel{};
        });
    }
};

// RGB samples from a local 2160p focused tile. The smaller fixtures use
// bilinear sampling of that crop, with coordinates fixed independently.
constexpr Wheel reference{3840,2160,{
    {1458,1373,{128,128,128}}, {1432,1376,{131,131,131}}, {1483,1376,{146,146,146}},
    {1445,1355,{215,158,215}}, {1472,1355,{214,160,218}}, {1458,1380,{0,0,0}},
    {1458,1398,{244,244,212}}, {1264,1376,{249,249,249}}, {1653,1376,{249,249,249}}
}};
constexpr Wheel medium{2560,1440,{
    {972,915,{129,129,129}}, {955,917,{140,140,140}}, {989,917,{143,143,143}},
    {963,903,{214,172,214}}, {981,903,{203,162,205}}, {972,920,{3,2,3}},
    {972,932,{200,200,176}}, {843,917,{249,249,249}}, {1102,917,{249,249,249}}
}};
constexpr Wheel small{1920,1080,{
    {729,686,{130,130,130}}, {716,688,{134,134,134}}, {741,688,{146,146,146}},
    {722,677,{212,185,212}}, {736,677,{196,169,198}}, {729,690,{4,4,6}},
    {729,699,{156,156,140}}, {632,688,{249,249,249}}, {826,688,{249,249,249}}
}};

constexpr bool verify(Wheel t) {
    if (!t.sample().shown || !t.sample().focused) return false;
    for (int i=0; i<9; ++i) {
        Wheel missing=t;
        missing.points[i].color={};
        if (missing.sample().shown) return false;
    }
    t.points[7].color={99,82,53};
    if (t.sample().shown) return false; // only one white edge
    t.points[8].color={107,84,53};
    if (!t.sample().shown || t.sample().focused) return false;
    ++t.points[3].y;
    if (t.sample().shown) return false; // misaligned highlights
    ++t.points[4].y;
    if (!t.sample().shown) return false;
    t.points[3].color={180,180,180};
    return !t.sample().shown;
}
static_assert(verify(reference) && verify(medium) && verify(small));

constexpr bool excluded(int w,int h) {
    bool read=false;
    auto tile=detectWheelTile(w,h,[&](int,int) { read=true; return WheelPixel{}; });
    return !read && !tile.shown && !tile.focused;
}
static_assert(excluded(0,0) && excluded(1280,720) && excluded(3440,1440) && excluded(1920,1200));
}

int main() { std::puts("Wheel detection checks passed"); }
