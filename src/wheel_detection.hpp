#pragma once

namespace zpefm {

struct WheelTile { bool shown=false, focused=false; };

struct WheelPixel {
    int r=-1, g=-1, b=-1;

    constexpr bool gray(int low, int high) const {
        return r>=low && r<=high && g>=r-10 && g<=r+10 && b>=r-10 && b<=r+10;
    }
    constexpr bool violet() const {
        return r>=65 && r<=235 && b>=r-10 && b<=r+15 && g>=r-78 && g<=r-15;
    }
    constexpr bool brass() const {
        return r>=130 && g>=r-8 && g<=r+8 && b>=r-53 && b<=r-10;
    }
};

// Coordinates refer to pixel centers in the original 2160p reference.
// The one-pixel gleams may move a row or mix with the adjacent metal as
// the wheel scales. Require the paired highlights on the same scanline.
template<class Read>
constexpr WheelTile detectWheelTile(int width, int height, Read read) {
    if (width<1920 || width>7680 || height<1080 || height>4320 || width*9!=height*16) return {};
    const auto pixel=[&](int x,int y,int row=0) {
        return read((2*x+1)*width/7680,(2*y+1)*height/4320+row);
    };
    if (!pixel(1458,1373).gray(105,155) || !pixel(1432,1376).gray(105,170)
        || !pixel(1483,1376).gray(115,175)) return {};

    const auto highlights=[&](int row) {
        return pixel(1445,1355,row).violet() && pixel(1472,1355,row).violet();
    };
    if (!highlights(0) && !highlights(1) && !highlights(-1)) return {};
    const auto shadow=[&](int row) { return pixel(1458,1380,row).gray(0,40); };
    if (!shadow(0) && !shadow(1) && !shadow(-1)) return {};
    const auto arc=[&](int row) {
        return pixel(1458,1398,row).brass() || pixel(1458,1402,row).violet();
    };
    if (!arc(0) && !arc(1) && !arc(-1)) return {};

    // Both sides of the selection rim must agree before covering a title.
    const auto left=pixel(1264,1376), right=pixel(1653,1376);
    const bool focused=left.gray(230,255);
    if (left.r<0 || right.r<0 || focused!=right.gray(230,255)) return {};
    return {true,focused};
}
}
