#include <cstring>

namespace reactionTest {
struct Host {
    bool male=false,combat=false,flee=false,shoot=false,loaded=false,on=false;
    int dict=0,clip=0;
    unsigned requests=0,releases=0,plays=0,stops=0;
};
inline Host host{};
}
namespace PED {
inline BOOL IS_PED_MALE(Entity) { return reactionTest::host.male; }
inline BOOL IS_PED_IN_COMBAT(Entity,Entity) { return reactionTest::host.combat; }
inline BOOL IS_PED_FLEEING(Entity) { return reactionTest::host.flee; }
inline BOOL IS_PED_SHOOTING(Entity) { return reactionTest::host.shoot; }
}
namespace STREAMING {
inline void REQUEST_ANIM_DICT(int dict) {
    reactionTest::host.dict=dict;
    ++reactionTest::host.requests;
}
inline BOOL HAS_ANIM_DICT_LOADED(int) { return reactionTest::host.loaded; }
inline void REMOVE_ANIM_DICT(int) { ++reactionTest::host.releases; }
}
namespace ENTITY {
inline BOOL IS_ENTITY_PLAYING_ANIM(Entity id,int dict,int clip,int flags) {
    auto& h=reactionTest::host;
    assert(id==sim::body && flags==3);
    return h.on && h.dict==dict && h.clip==clip;
}
}
namespace TASK {
inline void PLAY_ENTITY_SCRIPTED_ANIM(Entity id,Any block) {
    assert(id==sim::body && block && block%16==0);
    auto& h=reactionTest::host;
    const auto* data=reinterpret_cast<const unsigned char*>(block);
    int dict,duration;
    uint64_t flags[3];
    std::memcpy(&dict,data+8,4);
    std::memcpy(&h.clip,data+12,4);
    std::memcpy(&duration,data+40,4);
    std::memcpy(flags,data+56,24);
    assert(h.loaded && h.dict==dict && h.clip!=0 && duration>0 && duration<=1200);
    assert(!flags[0] && flags[1]==1 && flags[2]==0x8000);
    ++h.plays;
}
inline void STOP_ANIM_TASK(Entity id,int dict,int clip,float) {
    assert(ENTITY::IS_ENTITY_PLAYING_ANIM(id,dict,clip,3));
    reactionTest::host.on=false;
    ++reactionTest::host.stops;
}
}
