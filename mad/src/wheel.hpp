#pragma once
#include "hud.hpp"
#include "wheel_detection.hpp"

namespace zpefm::mad {
// The weapon getter reports the drawn weapon until the wheel closes. Check
// the brass icon and selection rim in the game's own client area. Never
// read the desktop or store captured pixels.
inline WheelTile meleeTile() {
#ifdef _WIN32
    const HWND game=GetForegroundWindow();
    DWORD pid=0;
    RECT rect{};
    if (!game || !GetWindowThreadProcessId(game,&pid) || pid!=GetCurrentProcessId()
        || !GetClientRect(game,&rect)) return {};
#ifdef ZPEFM_COMBINED
    const int width=rect.right, height=rect.bottom;
    if (width<1920 || width>7680 || height<1080 || height>4320 || width*9!=height*16) return {};
#endif
    const auto dc=GetDC(game);
    if (!dc) return {};
#ifdef ZPEFM_COMBINED
    // The carried melee weapon is known. Its icon can be a knife, bat or
    // knuckles. Only the opposing edges of the native selection rim matter.
    const auto edge=[&](int x) -> WheelPixel {
        const auto c=GetPixel(dc,(2*x+1)*width/7680,(2*1376+1)*height/4320);
        if (c==CLR_INVALID) return {};
        return {GetRValue(c),GetGValue(c),GetBValue(c)};
    };
    const auto left=edge(1264), right=edge(1653);
    ReleaseDC(game,dc);
    if (left.r<0 || right.r<0) return {};
    return {true,left.gray(230,255) && right.gray(230,255)};
#else
    const auto tile=detectWheelTile(rect.right,rect.bottom,[&](int x,int y) -> WheelPixel {
        const auto c=GetPixel(dc,x,y);
        if (c==CLR_INVALID) return {};
        return {GetRValue(c),GetGValue(c),GetBValue(c)};
    });
    ReleaseDC(game,dc);
    return tile;
#endif
#elif defined(ZPEFM_COMBINED)
    return {true,zpefmWheelFocused()};
#else
    const auto visible=zpefmWheelIcon();
    return {visible,visible && zpefmWheelFocused()};
#endif
}

// Compact block lettering stays consistent with Wine's fallback fonts.
inline void wordmark(float cx,float cy,float h,unsigned color,bool mad) {
    const float w=h*9.f/16.f;
    const float center=mad ? 1.5f : 2.09f;
    const auto line=[&](float a,float b,float c,float d) {
        drawLine(cx+(a-center)*w,cy+(b-.5f)*h,cx+(c-center)*w,cy+(d-.5f)*h,.15f*h,color);
    };
    if (mad) {
        line(.08f,.01f,.08f,.99f);
        line(.10f,.05f,.52f,.65f);
        line(.88f,.05f,.45f,.65f);
        line(.89f,.01f,.89f,.99f);

        line(1.15f,.97f,1.53f,.04f);
        line(1.59f,.04f,1.97f,.97f);
        line(1.47f,.08f,1.65f,.08f);
        line(1.31f,.65f,1.81f,.65f);

        line(2.23f,.01f,2.23f,.99f);
        line(2.23f,.08f,2.73f,.08f);
        line(2.68f,.05f,2.95f,.30f);
        line(2.92f,.25f,2.92f,.75f);
        line(2.95f,.70f,2.68f,.95f);
        line(2.73f,.92f,2.23f,.92f);
        return;
    }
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

inline void mouseKeycap(float cx,bool rightButton,float cy=.678f) {
    constexpr float h=.011f, w=h*9.f/16.f;
    drawRect(cx-.010f,cy-.0095f,.020f,.019f,0xF5F5F7FF);
    const auto ink=[&](float a,float b,float c,float d) {
        drawLine(cx+(a-1.30f)*w,cy+(b-.5f)*h,cx+(c-1.30f)*w,cy+(d-.5f)*h,.17f*h,0x242331FF);
    };
    const auto bowl=[&](float x,float y) {
        ink(x,y,x+.52f,y);
        ink(x+.48f,y-.02f,x+.60f,y+.10f);
        ink(x+.58f,y+.05f,x+.58f,y+.37f);
        ink(x+.60f,y+.32f,x+.48f,y+.44f);
        ink(x,y+.42f,x+.52f,y+.42f);
    };
    ink(.08f,0,.08f,1);
    if (rightButton) {
        bowl(.08f,.08f);
        ink(.33f,.49f,.69f,.96f);
    } else {
        ink(.08f,.92f,.65f,.92f);
    }
    ink(.93f,0,.93f,1);
    ink(.94f,.05f,1.35f,.64f);
    ink(1.69f,.05f,1.28f,.64f);
    ink(1.70f,0,1.70f,1);
    ink(1.96f,0,1.96f,1);
    bowl(1.96f,.08f);
    bowl(1.96f,.50f);
}

inline void wheelHint(WheelTile tile,bool mad,bool paired) {
    if (!tile.shown) return;
    const unsigned accent=mad ? 0xFF9973FF : 0x7DF8F0FF;
    // The bottom strip stays inside the same tile as the knuckles.
    drawRect(.3311f,.664f,.0974f,.028f,0x242331F1);
    wordmark(.3798f,.678f,.0176f,(tile.focused || mad) ? accent : 0xFFFFFFFF,mad);
    if (tile.focused) {
        if (paired) mouseKeycap(.3445f,true);
        if (paired) mouseKeycap(.4151f,false);
        // Replace only the focused title. Keep the native MELEE caption.
        drawRect(.444f,.452f,.112f,.038f,0x1C1A25FF);
        wordmark(.5f,.468f,.021f,accent,mad);
        if (!paired) return;
        constexpr unsigned inactive=0x68677AFF;
        drawRect(.492f,.483f,.0065f,.003f,mad ? inactive : accent);
        drawRect(.5015f,.483f,.0065f,.003f,mad ? accent : inactive);
    }
}

#ifdef ZPEFM_COMBINED
inline bool toolWheel(bool cable) {
    const auto tile=meleeTile();
    if (!tile.shown) return false;
    wheelHint(tile,cable,false);
    // Keep both shortcuts readable without obscuring the native weapon icon.
    const auto key=[](float cx,bool two,bool selected) {
        const unsigned accent=two ? 0xFF9973FF : 0x7DF8F0FF;
        drawRect(cx-.0056f,.668f,.0112f,.020f,selected ? accent : 0xC6C5CEFF);
        const auto ink=[cx](float x,float y,float a,float b) {
            drawLine(cx+x*.00675f,.672f+y*.012f,cx+a*.00675f,.672f+b*.012f,.002f,0x242331FF);
        };
        if (two) {
            ink(-.31f,.24f,-.15f,.08f);
            ink(-.15f,.08f,.18f,.08f);
            ink(.18f,.08f,.30f,.23f);
            ink(.30f,.23f,.30f,.39f);
            ink(.30f,.39f,-.30f,.92f);
            ink(-.30f,.92f,.33f,.92f);
        } else {
            ink(-.25f,.31f,.04f,.08f);
            ink(.04f,.08f,.04f,.92f);
            ink(-.23f,.92f,.31f,.92f);
        }
    };
    key(.3445f,false,!cable);
    key(.4151f,true,cable);
    return tile.focused;
}
#endif
}
