#pragma once
#include "hud.hpp"
#include "wheel_detection.hpp"

namespace zpefm {
// The weapon getter reports the drawn weapon until the wheel closes. For the
// cosmetic label only, check the brass icon and selection rim in the game's
// own client area. No desktop reads, saved pixels or input decisions.
inline WheelTile meleeTile() {
#ifdef _WIN32
    const HWND game=GetForegroundWindow();
    DWORD pid=0;
    RECT rect{};
    if (!game || !GetWindowThreadProcessId(game,&pid) || pid!=GetCurrentProcessId()
        || !GetClientRect(game,&rect)) return {};
    const auto dc=GetDC(game);
    if (!dc) return {};
    const auto tile=detectWheelTile(rect.right,rect.bottom,[&](int x,int y) -> WheelPixel {
        const auto c=GetPixel(dc,x,y);
        if (c==CLR_INVALID) return {};
        return {GetRValue(c),GetGValue(c),GetBValue(c)};
    });
    ReleaseDC(game,dc);
    return tile;
#else
    const auto visible=zpefmWheelIcon();
    return {visible,visible};
#endif
}

// Compact block lettering stays consistent with Wine's fallback fonts.
inline void wordmark(float cx,float cy,float h,unsigned color) {
    const float w=h*9.f/16.f;
    const auto line=[&](float a,float b,float c,float d) {
        drawLine(cx+(a-2.09f)*w,cy+(b-.5f)*h,cx+(c-2.09f)*w,cy+(d-.5f)*h,.15f*h,color);
    };
    // ZPEFM
    line(.02f,.08f,.66f,.08f);
    line(.60f,.10f,.08f,.90f);
    line(.02f,.92f,.66f,.92f);
    line(.89f,.01f,.89f,.99f);
    line(.89f,.08f,1.36f,.08f);
    line(1.31f,.06f,1.44f,.19f);
    line(1.42f,.14f,1.42f,.45f);
    line(1.44f,.40f,1.31f,.53f);
    line(.89f,.51f,1.36f,.51f);
    for (float x : {1.73f,2.53f}) {
        line(x,.01f,x,.99f);
        line(x,.08f,x+.53f,.08f);
        line(x,.49f,x+.45f,.49f);
    }
    line(1.73f,.92f,2.26f,.92f);
    line(3.30f,.01f,3.30f,.99f);
    line(3.32f,.05f,3.71f,.64f);
    line(4.09f,.05f,3.70f,.64f);
    line(4.11f,.01f,4.11f,.99f);
}

inline void wheelHint() {
    const auto tile=meleeTile();
    if (!tile.shown) return;
    // The bottom strip stays inside the same tile as the knuckles.
    drawRect(.3311f,.664f,.0974f,.028f,0x242331F1);
    wordmark(.3798f,.678f,.0176f,tile.focused ? 0x7DF8F0FF : 0xFFFFFFFF);
    if (tile.focused) {
        // Replace only the focused title. Keep the native MELEE caption.
        drawRect(.444f,.452f,.112f,.038f,0x1C1A25FF);
        wordmark(.5f,.471f,.0225f,0x7DF8F0FF);
    }
}
}
