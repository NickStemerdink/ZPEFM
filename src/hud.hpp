#pragma once
#include <natives.h>
#include <initializer_list>

namespace zpefm {

// Do not resize the Wine XShm surface when changing between the tile, its
// focused title and the reticle. Pending image transfers can outlive a resize.
inline void hudBounds() {
    drawRect(.328f,.421f,.0003f,.0005f,0x00000001);
    drawRect(.559f,.696f,.0003f,.0005f,0x00000001);
}

// ViceHook clears its drawing list every tick, including while giveWeapon
// waits. Keep the Wine window mapped across death and respawn so a held
// movement key can be released without a change of window focus.
inline void keepOverlay() {
    if (getGameVersion()!=1794606036u || !gameStoryKnown()) return;
    for (;;) {
        hudBounds();
        WAIT(0);
    }
}

inline void reticle(bool target, bool holding, unsigned shotAge, bool pulling) {
    constexpr unsigned white=0xF5FAFFFF, cyan=0x62F1F4FF, amber=0xFFC162FF;
    const bool burst=shotAge<250;
    const unsigned accent=burst || holding ? amber : cyan;
    const unsigned aim=target || holding || burst || pulling ? accent : white;

    // Three jaws close around the aim point. Work in screen heights so the
    // angles remain equal in the launcher's 16:9 viewport.
    constexpr float aspect=9.f/16.f;
    constexpr float axes[][2]={{0,-1},{.8660254f,.5f},{-.8660254f,.5f}};
    const float flash=burst ? 1.f-shotAge/250.f : 0.f;
    const float radius=(holding ? .009f : target ? .013f : .017f)+.014f*flash*flash;
    for (const auto& axis : axes) {
        const float u=axis[0], v=axis[1];
        auto stroke=[&](float start,float end,float side,float width,unsigned color) {
            drawLine(.5f+aspect*u*start,.5f+v*start,
                     .5f+aspect*(u*end-v*side),.5f+v*end+u*side,width,color);
        };
        for (float side : {-.006f,.006f}) {
            stroke(radius-.0007f,radius+.0055f,side,.0048f,0x06121BD9);
            stroke(radius,radius+.005f,side,.0024f,aim);
        }
        if (burst) {
            const float edge=.071f-.047f*flash*flash;
            stroke(edge-.018f*flash,edge,0,.003f,0xFFCA6900u | unsigned(255*flash));
        }
    }
    drawRect(.5f-.003f*aspect,.497f,.006f*aspect,.006f,0x06121BDC);
    drawRect(.5f-.0016f*aspect,.4984f,.0032f*aspect,.0032f,white);
}
}
