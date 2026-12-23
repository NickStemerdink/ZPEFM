#pragma once
#include "target.hpp"
#include "melee.hpp"
#include <array>
#include <cstddef>

namespace zpefm::mad {

// Lowercase dictionary and clip names from ViceHook 0.15.0's clip list.
constexpr int animationKey(const char* name) {
    uint32_t key=0;
    for (;*name;++name) {
        key+=static_cast<unsigned char>(*name);
        key+=key<<10;
        key^=key>>6;
    }
    key+=key<<3;
    key^=key>>11;
    return static_cast<int>(key+(key<<15));
}

// PLAY_ENTITY_SCRIPTED_ANIM reads a settings block after an eight-byte
// header. Use the reviewed ViceMenu layout with a finite, nonlooping clip.
struct alignas(16) ReactionClip {
    uint64_t header=0;
    int32_t dictionary=0,clip=0,pad=0;
    float speed=1.f,weight=1.f,reserved=0.f,blendIn=.125f,blendOut=.125f;
    int32_t duration=1100;
    uint32_t unused[3]{};
    uint64_t flags[3]{0,1,0x8000};
    float start=-1.f;
    unsigned char tail[172]{};
};
static_assert(sizeof(ReactionClip)==256 && offsetof(ReactionClip,dictionary)==8 &&
              offsetof(ReactionClip,duration)==40 && offsetof(ReactionClip,flags)==56 &&
              offsetof(ReactionClip,start)==80);

struct Reactions {
    static constexpr int dictionaries[]={
        animationKey("gameplay@gestures@amb@female@neutral@reacts@annoyed"),
        animationKey("gameplay@gestures@amb@male@neutral@reacts@annoyed")
    };
    static constexpr int clips[]={animationKey("annoyed_01"),animationKey("annoyed_02"),
                                  animationKey("annoyed_03"),animationKey("annoyed_04")};
    enum class State { waiting, starting, playing, done };
    struct Entry {
        Target body{};
        unsigned pinned=0,started=0,group=0;
        int clip=0;
        State state=State::done;
    };
    // Keep entries after playback to suppress repeated clicks at a junction.
    std::array<Entry,12> entries{};
    bool requested[2]{};
    unsigned variant=0;

    static bool willing(const Target& body,const melee::Frame& f) {
        const auto id=body.id;
        return id!=f.held && !body.seat && body.upright() && PED::IS_PED_HUMAN(id) &&
            PED::IS_PED_ON_FOOT(id) && !PED::IS_PED_IN_COMBAT(id,{}) &&
            !PED::IS_PED_FLEEING(id) && !PED::IS_PED_SHOOTING(id) &&
            ENTITY::GET_ENTITY_SPEED(id)<3.f;
    }

    void pin(const Target& body,const melee::Frame& f) {
        if (body.kind!=Kind::person || f.phase!=melee::Phase::equipped) return;
        Entry* slot=nullptr;
        for (auto& e:entries) {
            if (e.state==State::done && (!e.body.id.valid() || f.now-e.pinned>=5000)) slot=&e;
            else if (e.body.id==body.id && e.body.key==body.key) return;
        }
        if (!slot || !body.valid(f.player) || !willing(body,f)) {
            logLine("MAD | reaction skipped, busy or unavailable");
            return;
        }
        const unsigned group=PED::IS_PED_MALE(body.id) ? 1 : 0;
        if (!requested[group]) {
            STREAMING::REQUEST_ANIM_DICT(dictionaries[group]);
            requested[group]=true;
        }
        *slot={body,f.now,0,group,clips[variant++%4],State::waiting};
        logLine("MAD | annoyed gesture requested");
    }

    // Release only dictionaries requested here. Called from the script
    // thread. Destruction on plugin unload never invokes a game native.
    void reset() {
        for (unsigned i=0;i<2;++i)
            if (requested[i]) STREAMING::REMOVE_ANIM_DICT(dictionaries[i]);
        *this={};
    }

    template<class StillAttached>
    void tick(const melee::Frame& f,StillAttached attached) {
        if (f.phase==melee::Phase::reset) { reset(); return; }
        if (!requested[0] && !requested[1]) return;
        bool needed[2]{};
        for (auto& e:entries) {
            if (e.state==State::done) continue;
            const auto id=e.body.id;
            const int dict=dictionaries[e.group];
            const bool valid=e.body.valid(f.player);
            if (!valid || f.phase!=melee::Phase::equipped || f.grip ||
                !attached(e.body) || !willing(e.body,f)) {
                if (valid && e.state!=State::waiting && ENTITY::IS_ENTITY_PLAYING_ANIM(id,dict,e.clip,3))
                    TASK::STOP_ANIM_TASK(id,dict,e.clip,1.f);
                logLine("MAD | reaction canceled, released or busy");
                e.state=State::done;
            } else if (e.state==State::waiting) {
                if (f.now-e.pinned>700) {
                    logLine("MAD | reaction expired while loading");
                    e.state=State::done;
                } else if (STREAMING::HAS_ANIM_DICT_LOADED(dict)) {
                    ReactionClip settings{};
                    settings.dictionary=dict;
                    settings.clip=e.clip;
                    TASK::PLAY_ENTITY_SCRIPTED_ANIM(id,reinterpret_cast<Any>(&settings));
                    e.started=f.now;
                    e.state=State::starting;
                }
            } else {
                const auto age=f.now-e.started;
                const bool on=ENTITY::IS_ENTITY_PLAYING_ANIM(id,dict,e.clip,3);
                if (on && e.state==State::starting) {
                    logLine("MAD | annoyed gesture playing");
                    e.state=State::playing;
                }
                if (on && age>1250) {
                    TASK::STOP_ANIM_TASK(id,dict,e.clip,1.f);
                    e.state=State::done;
                } else if (!on && (e.state==State::playing || age>500)) {
                    if (e.state==State::starting) logLine("MAD | annoyed gesture not confirmed");
                    e.state=State::done;
                }
            }
            if (e.state!=State::done) needed[e.group]=true;
        }
        for (unsigned i=0;i<2;++i) if (requested[i] && !needed[i]) {
            STREAMING::REMOVE_ANIM_DICT(dictionaries[i]);
            requested[i]=false;
        }
    }
};

}
