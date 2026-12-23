// Exercise shared input and physics on the real SDK's value types.
#include "plugin.cpp"
#include "reaction_stubs.inc"
namespace PED {
inline bool airborne=false;
inline BOOL IS_PED_JUMPING(Ped) { return airborne; }
inline BOOL IS_PED_CLIMBING(Ped) { return false; }
inline BOOL IS_PED_FALLING(Ped) { return false; }
inline BOOL IS_PED_VAULTING(Ped) { return false; }
inline BOOL IS_PED_SWIMMING(Ped) { return false; }
}
namespace zpefm::mad {
inline unsigned nudges=0;
inline Vector3 lastNudge{};
inline bool nudge(Ped player,Vector3,Vector3 step) {
    assert(player==sim::player && !sim::world.inCar && !PED::airborne);
    ++nudges;
    lastNudge=step;
    return !sim::world.obstruction;
}
}
namespace ENTITY {
inline Vector3 GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(Entity id,Vector3 position) {
    return position-GET_ENTITY_COORDS(id,FALSE);
}
inline int health=150;
inline unsigned restores=0;
inline int GET_ENTITY_HEALTH(Entity id) { assert(id==sim::body); return health; }
inline void SET_ENTITY_HEALTH(Entity id,int value,Entity source,BOOL,BOOL) {
    assert(id==sim::body && !source.valid() && sim::world.ragdoll && health==10);
    health=value;
    ++restores;
}
}
#include "drawing.inc"
#include "mad.cpp"
#include "drag.inc"
#include "player_mask.inc"
#include "aim.inc"
#include "visuals.inc"
#include "depth.inc"
#include "player_contact.inc"
#include "player_spring.inc"
#include "reaction.inc"
#include <cassert>
#include <cstdio>

using namespace zpefm;
using namespace sim;
using mad::device;

void press(DWORD k,bool down=true) {
    if (k==VK_TAB) world.wheel=down;
#ifdef ZPEFM_COMBINED
    assert(registeredKeys);
    const unsigned bit=k==VK_LBUTTON ? 1u : k==VK_RBUTTON ? 2u : 0u;
    if (down) world.buttons|=bit;
    else world.buttons&=~bit;
    registeredKeys(k,1,0,FALSE,FALSE,!down,!down);
#else
    mad::keyEvent(k,1,0,FALSE,FALSE,!down,!down);
    onKey(k,1,0,FALSE,FALSE,!down,!down);
#endif
}
struct Done {};
void scriptWait(DWORD delay) {
    assert(!delay && world.ms<6000);
    world.ms+=20;
    if (world.ms>=2200) {
        const auto frame=(world.ms-2200)/20;
        switch (frame) {
#ifdef ZPEFM_COMBINED
        case 0:
            assert(!device.chosen && !device.active);
            world.focusedTile=false;
            press(VK_TAB);
            break;
        case 1: press(VK_LBUTTON); break;
        case 2:
            assert(!world.title && world.tile);
            press(VK_LBUTTON,false);
            world.focusedTile=true;
            break;
        case 3:
            assert(world.title && !world.madTitle);
            press(VK_LBUTTON);
            break;
        case 8:
            assert(world.madTitle && world.mouseBlocked && world.blockedActions==0x3fff);
            press(VK_LBUTTON,false);
            world.selected=knuckles;
            press(VK_TAB,false);
            break;
#else
        case 0:
            assert(!device.chosen && !device.active);
            world.focusedTile=false;
            press(VK_TAB);
            break;
        case 1: press(VK_LBUTTON); break;
        case 2:
            assert(!world.title && !device.draft);
            press(VK_LBUTTON,false);
            world.focusedTile=true;
            break;
        case 3:
            assert(world.title && !world.madTitle);
            press(VK_LBUTTON);
            break;
        case 8:
            assert(world.madTitle && device.draft);
            press(VK_TAB,false);
            break;
#endif
        case 9:
            assert(!world.writes && !world.activations && world.clearBlocked);
            assert(device.chosen && device.active && !device.pin.valid());
            press(VK_LBUTTON,false);
            break;
        case 10: press(VK_LBUTTON); break;
        case 11:
            assert(device.pin.valid() && world.cue=="PIN");
            press(VK_LBUTTON,false);
            break;
        case 12:
            world.aimTrailer=true;
            world.cablesDrawn=0;
            press(VK_LBUTTON);
            break;
        case 13:
            assert(device.net.links.size()==1 && world.cue=="LINK" && world.cablesDrawn);
            assert(device.pin.body.id==trailer && !world.writes && !world.trailerWrites);
            press(VK_LBUTTON,false);
            press(VK_TAB);
            break;
        case 14:
#ifdef ZPEFM_COMBINED
            assert(world.madTitle && !world.mouseBlocked && !world.clearBlocked);
#else
            assert(world.madTitle && !world.clearBlocked);
#endif
            press(VK_RBUTTON);
            break;
        case 15:
#ifdef ZPEFM_COMBINED
            assert(world.rightBlocked && world.title && world.blockedActions==0x3fff);
            press(VK_RBUTTON,false);
#else
            assert(!world.madTitle && world.title);
#endif
            press(VK_TAB,false);
            world.aimTrailer=false;
            break;
        case 16:
            assert(!device.chosen && !device.active && device.net.links.size()==1);
            assert(!held.id.valid() && !world.writes && !world.clearBlocked);
            press(VK_RBUTTON,false);
            break;
        case 17: press(VK_RBUTTON); break;
        case 18:
            assert(held.id==body && world.cue=="GRAB");
            press(VK_LBUTTON);
            break;
        case 19:
            assert(held.id==body && world.writes==2);
            press(VK_LBUTTON,false);
            break;
        case 20:
            assert(!held.id.valid() && world.velocity.y==vehicleBlastSpeed && world.cue=="LAUNCH");
            press(VK_RBUTTON,false);
            break;
        case 37:
            assert(world.trailerWrites && world.trailerVelocity.y>45.f);
            assert(device.net.links.size()==1 && world.velocity.y<vehicleBlastSpeed);
            world.selected=fists;
            world.scroll+=120;
            break;
        case 38:
            assert(device.net.links.size()==1 && !world.clearBlocked && !world.mouseBlocked && !world.rightBlocked);
            press(VK_TAB);
            break;
#ifdef ZPEFM_COMBINED
        case 39: press('2'); break;
#else
        case 39: press('Z'); break;
#endif
        case 40:
#ifdef ZPEFM_COMBINED
            assert(world.madTitle && !world.mouseBlocked);
            press('2',false);
#else
            assert(world.madTitle);
#endif
            press('Z',false);
            press(VK_TAB,false);
            world.selected=knuckles;
            break;
        case 41: press('R'); break;
        case 42:
            assert(device.net.links.empty() && world.cue=="CUT");
            press(VK_TAB);
            break;
        case 43:
            assert(world.clearBlocked);
            press('R',false);
            press('Q');
            break;
        case 44:
            assert(!world.title && !world.tile && !world.clearBlocked);
            press(VK_LBUTTON);
            break;
        case 45:
            press(VK_LBUTTON,false);
            press('Q',false);
            press(VK_TAB,false);
#ifdef ZPEFM_COMBINED
            world.selected=fists;
#endif
            break;
        case 46:
            assert(device.chosen && !device.pin.valid());
            press('3');
            break;
        case 47:
            assert(!world.modeBlocked && world.cue!="MODE_UP");
            press('3',false);
            press(VK_TAB);
            break;
#ifdef ZPEFM_COMBINED
        case 48: press('1'); break;
#else
        case 48: press('Z'); break;
#endif
        case 49:
            press('Z',false);
            press(VK_TAB,false);
#ifdef ZPEFM_COMBINED
            world.selected=knuckles;
            press('1',false);
#endif
            break;
        case 50:
            assert(!device.chosen && world.modeBlocked);
            world.ray=false;
            world.pos={21,39,4};
            world.velocity={};
            world.writes=0;
            press('1');
            break;
        case 51:
            assert(world.cue=="MODE_UP");
            press('1',false);
            press(VK_LBUTTON);
            break;
        case 52: press(VK_LBUTTON,false); break;
        case 53:
            assert(wave.live && !world.writes && world.cue=="PULSE");
            break;
        case 80:
            assert(world.writes==1 && world.velocity.y>15.f);
            assert(!device.pin.valid());
            press('1');
            break;
        case 81:
            assert(world.cue=="MODE_DOWN");
            press('1',false);
#ifdef ZPEFM_COMBINED
            assert(mad::linked && wave.live);
            reloadHandler();
            assert(!wave.live && !mad::linked && !device.active && device.net.links.empty());
#else
            beforeReload();
#endif
            throw Done{};
        }
        if (frame>=20) {
            world.pos=world.pos+world.velocity*.02f;
            world.trailerPosition=world.trailerPosition+world.trailerVelocity*.02f;
        }
    }
    drawing::reset();
    world.blockedActions=0;
    world.tile=world.title=world.madTitle=world.clearBlocked=false;
    world.modeBlocked=world.mouseBlocked=world.rightBlocked=world.firingBlocked=false;
}

// Exercise the real frame bridge with the exact RMB then LMB sequence.
// Simulate different transient flags because old logs did not identify one.
enum class Handoff { regular, attached, mission, queued, cancel, protectedPed, replaced, rider };
Handoff scenario;
void pickupWait(DWORD delay) {
    assert(!delay && world.ms<6000);
    world.ms+=20;
    drawing::reset();
#ifdef ZPEFM_COMBINED
    if (world.ms==2160) { press('2'); press('2',false); }
#endif
    if (world.ms<2200) return;
    const unsigned frame=(world.ms-2200)/20;
    auto& net=device.net;
    if (frame==0) {
        device.chosen=true;
        press(VK_LBUTTON);
    }
    if (frame==1) {
        assert(device.pin.body.id==body && !world.scenarioExits);
        press(VK_LBUTTON,false);
        world.wall=true;
    }
    if (frame==2) press(VK_LBUTTON);
    if (frame==3) {
        assert(net.links.size()==1 && !world.scenarioExits && !world.knockouts);
        world.scenario=world.wall=false;
        press(VK_LBUTTON,false);
        press(VK_TAB);
    }
    if (frame==4) press(VK_RBUTTON);
    if (frame==5) {
        press(VK_RBUTTON,false);
        press(VK_TAB,false);
#ifdef ZPEFM_COMBINED
        press('1'); press('1',false);
#endif
    }
    if (frame==6) {
        assert(!device.chosen && net.links.size()==1);
        press(VK_RBUTTON);
    }
    if (frame==7) {
        assert(held.id==body && world.suspended && net.links.size()==1);
        world.entryFlag=true; // A dispatch task, without an actual vehicle to enter.
        if (scenario==Handoff::attached) world.attached=true;
        else if (scenario!=Handoff::regular) world.mission=true;
    }
    if (frame==8 && scenario!=Handoff::regular) {
        assert(held.id==body && !world.suspended && net.links.size()==1 && net.nodes[0].waiting);
        assert(world.writes==1 && world.steps==1);
        if (scenario==Handoff::queued || scenario==Handoff::cancel) press(VK_LBUTTON);
        if (scenario==Handoff::replaced) ++world.key;
        if (scenario==Handoff::rider) world.rider=true;
    }
    if (frame==9) press(VK_LBUTTON,false);
    if (frame==10 && scenario==Handoff::cancel) press(VK_RBUTTON,false);
    if (frame==11 && scenario!=Handoff::protectedPed) world.attached=world.mission=false;
    if (scenario==Handoff::protectedPed || scenario==Handoff::replaced ||
        scenario==Handoff::rider || scenario==Handoff::cancel) {
        if (frame==23) {
            assert(!held.id.valid() && !world.suspended && !world.knockouts && world.writes==1);
            assert(net.links.size()==unsigned(scenario==Handoff::cancel));
            throw Done{};
        }
        return;
    }
    const unsigned fire=scenario==Handoff::queued ? 11 : 30;
    if (frame==27 && fire==30) {
        assert(held.id==body && world.steps>10 && net.links.size()==1);
        press(VK_LBUTTON);
    }
    if (frame==fire && fire==30) press(VK_LBUTTON,false);
    if (frame==fire+1) {
        assert(!held.id.valid() && !world.suspended && world.knockouts==1 && world.cue=="LAUNCH");
        world.ragdoll=true;
        press(VK_RBUTTON,false);
    }
    if (frame==fire+2) assert(world.velocity.y==blastSpeed);
    if (frame>=fire+2) world.pos=world.pos+world.velocity*.02f;
    if (frame==fire+50) {
        assert(net.links.size()==1 && world.velocity.y<0 && world.knockouts==1);
        throw Done{};
    }
}

int main() {
    testPlayerContact();
    testPlayerSpring();
    testReactions();
    testDrag();
    testAim();
    testPlayerMask();
    testDrawing();
    testDepthBatch();
    #include "spring.inc"
    #include "barrier.inc"
    #include "ricochet.inc"
    #include "moving_band.inc"
    #include "traffic.inc"
#ifdef ZPEFM_COMBINED
    assert(DllMain(&world,DLL_PROCESS_ATTACH,nullptr));
    assert(pluginModule==&world && mad::module==pluginModule && reloadHandler==beforeReload);
    assert(registeredScripts[0]==mad::keepCableSurface && registeredScripts[1]==run);
    assert(registeredKeys==onKey && melee::partner()==melee::dispatch);
#else
    pluginModule=mad::module=&world;
    melee::testPartner=&MadFrameV1;
#endif
#ifdef ZPEFM_COMBINED
    world.selected=fists;
#endif
    world.car=world.trailerExists=world.cablesEnabled=true;
    world.trailerPosition.x+=2;
    try { run(); } catch (const Done&) {}
#ifndef ZPEFM_COMBINED
    assert(mad::linked);
    mad::unload();
#endif
    std::puts("Native wheel, ZPEFM Pulse impact and both mode sounds passed");
#ifdef ZPEFM_COMBINED
    #include "grab.inc"
    #include "tools.inc"
#endif
    waitHandler=pickupWait;
    for (const auto kind : {Handoff::regular,Handoff::attached,Handoff::mission,Handoff::queued,
                            Handoff::cancel,Handoff::protectedPed,Handoff::replaced,Handoff::rider}) {
        scenario=kind;
        world={};
        world.ped=world.scenario=world.cablesEnabled=true;
        world.key=0x186203F95F2451F4ull;
        world.pos.y=origin.y+6.2f;
        press(VK_RBUTTON,false);
        press(VK_LBUTTON,false);
        try { run(); } catch (const Done&) {}
#ifdef ZPEFM_COMBINED
        reloadHandler();
        assert(!mad::linked && !held.id.valid() && device.net.links.empty());
#else
        mad::unload();
#endif
    }
    waitHandler=scriptWait;
    std::puts("MAD and ZPEFM linked pedestrian pickup, recovery, cancellation and full-speed launch passed");
    world={};
    world.cablesEnabled=true;
    world.ped=true;
    melee::Frame f{player,{},500,500,melee::Phase::equipped,0,0};
    auto frame=[&](bool right,bool left) {
        drawing::reset();
        f.now+=20;
        f.wall+=20;
        f.grip=right;
        f.attack=left;
        assert(device.tick(f,false));
        assert(drawing::onlyGeometry());
    };
    auto click=[&]() { frame(false,true); frame(false,false); };
    auto cut=[&]() { frame(true,false); frame(false,false); };
    auto& net=device.net;
    click();
    assert(device.pin.valid() && device.active && world.cue=="PIN");
    assert(drawing::cable() && drawing::has(mad::locked>>8));
    assert(world.poses==2 && !world.writes && !world.activations);
    const auto handPosition=ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(player,42);
    assert(length(device.lead.span.to-handPosition)<.0001f && !device.lead.span.fittingB);
    for (auto bad : {origin, origin+Vector3{0,0,2}, Vector3{NAN,0,0}}) {
        assert(length(mad::Lead::gripPoint(origin,world.hand,bad)-world.hand)<.0001f);
    }
    assert(length(device.lead.span.from-device.pin.point())<.0001f);
    const auto wrist=world.hand;
    world.angles.x=.35f;
    frame(false,false);
    assert(world.hand.z>wrist.z && length(device.lead.span.to-handPosition)<.0001f);
    device.lead.handIndex=-2;
    frame(false,false);
    assert(length(device.lead.span.to-world.hand)<.0001f);
    world.angles={};
    click(); // No self-link.
    assert(device.pin.valid() && net.links.empty());
    world.wall=true;
    frame(false,true);
    assert(net.links.size()==1 && device.pin.fixed);
    assert(drawing::has(mad::cutting>>8) && world.cue=="LINK");
    assert(!device.lead.nextStation && !device.hand.carrying);
    const auto rest=net.links[0].spring.rest;
    for (int i=0;i<8;i++) frame(false,true);
    assert(net.links[0].spring.rest==rest);
    for (int i=0;i<12;i++) frame(false,true);
    assert(net.reeling && device.hand.carrying && drawing::has(mad::locked>>8));
    assert(net.links[0].spring.rest<rest && world.steps && !world.knockouts && !world.suspended);
    frame(false,false);
    assert(!net.reeling && !device.hand.carrying);
    const auto poses=world.poses;
    frame(false,false);
    assert(world.poses==poses && !device.lead.nextStation && device.pin.valid());
    world.mission=true;
    frame(false,false);
    assert(net.links.empty() && net.nodes.empty());
    assert(device.lead.nextStation && device.pin.fixed && world.cue=="CUT");
    const auto history=cueHistory;
    frame(false,false);
    assert(cueHistory==history && length(device.lead.span.to-handPosition)<.0001f);
    cut();
    assert(!device.pin.valid() && world.cue=="CUT");
    world.mission=false;
    world.wall=false;
    world.castStatus=1;
    click();
    assert(!device.pin.valid());
    world.castStatus=2;
    click();
    assert(device.pin.valid());
    world.key++;
    frame(false,false);
    assert(!device.pin.valid());

    assert(drawing::has(mad::missed>>8) && world.cue=="CUT");
    world={};
    world.ped=world.cablesEnabled=true;
    click();
    world.rider=true;
    world.wall=true;
    click();
    assert(device.pending && device.pin.body.id==body && net.links.empty());
    assert(drawing::has(mad::locked>>8) && !world.writes && !drawing::cable() && world.cue=="PIN");
    world.rider=false;
    frame(false,false);
    assert(!device.pending && device.pin.body.id==body);
    click();
    assert(net.links.size()==1 && net.nodes.front().end.body.id==body);
    cut();
    assert(net.links.empty());
    world.wall=false;
    click();
    world.mission=true;
    for (int i=0;i<20;++i) frame(false,false);
    assert(!device.pin.valid() && !device.pending && drawing::has(mad::missed>>8) && world.cue=="CUT");
    world.mission=false;
    click();
    world.key++;
    world.wall=true;
    click();
    assert(!device.pin.valid() && net.links.empty() && drawing::has(mad::missed>>8) && world.cue=="CUT");

    // A, B and C in three clicks. Reject B-C in reverse without losing C.
    world={};
    world.cablesEnabled=world.car=world.trailerExists=true;
    world.pos.x+=5;
    world.trailerPosition.x+=3;
    click();
    world.aimTrailer=true;
    click();
    world.wall=true;
    click();
    assert(net.links.size()==2 && net.nodes.size()==3 && device.pin.fixed);
    assert(drawing::cable() && drawing::has(mad::cutting>>8) && world.cue=="LINK");
    assert(net.links[0].b==net.links[1].a && world.activations==2);
    world.wall=false;
    click();
    assert(net.links.size()==2 && device.pin.fixed);
    // Cut A-B. Moving to C while holding the button must not sever B-C.
    world.aimTrailer=false;
    frame(true,false);
    assert(!device.pin.valid() && world.cue=="CUT" && net.links.size()==1);
    assert(net.nodes.size()==2 && net.nodes[net.links[0].a].end.body.id==trailer);
    assert(net.nodes[net.links[0].b].end.fixed);
    world.wall=true;
    frame(true,false);
    assert(net.links.size()==1);
    frame(false,false);
    cut();
    assert(net.links.empty() && net.nodes.empty());

    world.wall=false;
    click();
    world.aimTrailer=true;
    click();
    world.ray=false;
    cut(); // End this chain without cutting the off-centre cable.
    assert(!device.pin.valid() && net.links.size()==1);
    const float previous=net.links[0].spring.rest;
    for (int i=0;i<14;i++) frame(false,true);
    assert(net.reeling && net.links[0].spring.rest<previous);
    frame(false,false);
    world.wall=true;
    click();
    assert(device.pin.fixed && net.links.size()==1);
    world.wall=false;
    world.ray=true;
    click();
    assert(net.links.size()==2 && net.nodes.size()==3);
    cut(); // At a junction, cut the newest link first.
    assert(net.links.size()==1 && !net.nodes[0].end.fixed && !net.nodes[1].end.fixed);
    cut();
    assert(net.links.empty());

    // Gripping an existing endpoint must never reel a different pair.
    world.velocity=world.trailerVelocity={};
    world.aimTrailer=false;
    auto car=mad::pick(player,camera(player));
    world.aimTrailer=true;
    auto trailerEnd=mad::pick(player,camera(player));
    mad::End post{};
    post.fixed=true;
    post.body.at=origin+Vector3{4,5,0};
    assert(net.connect(car,post,f.now));
    post.body.at.x+=4;
    assert(net.connect(trailerEnd,post,f.now));
    const float carRest=net.links[0].spring.rest, trailerRest=net.links[1].spring.rest;
    world.aimTrailer=false;
    click();
    assert(device.lead.nextStation && device.pin.same(car));
    for (int i=0;i<14;++i) {
        world.pos=world.pos+world.velocity*.02f;
        frame(false,true);
    }
    assert(net.reeling && net.links[0].spring.rest<carRest && !device.lead.nextStation);
    assert(net.links[1].spring.rest==trailerRest);
    mad::clearKey=true;
    frame(false,false);
    mad::clearKey=false;
    frame(false,false);
    assert(!device.pin.valid() && net.links.empty() && !device.lead.nextStation);
    world.aimTrailer=true;

    // A cable crossing the sight can be cut midway with no entity hit.
    world.pos.x=17;
    world.trailerPosition.x=23;
    click();
    world.aimTrailer=false;
    click();
    world.ray=false;
    cut();
    assert(net.links.empty() && net.nodes.empty());

    // A cached body for attaching must not turn a miss into a cut.
    // The existing fixture sits away from the centre of the vehicle.
    world={};
    world.cablesEnabled=world.car=true;
    auto socket=mad::pick(player,camera(player));
    socket.atHit(world.pos+Vector3{3.f,0,0});
    post.body.at=world.pos+Vector3{7.f,0,0};
    assert(net.connect(socket,post,f.now));
    click();
    assert(device.pin.same(socket) && device.aim.center.same(socket));
    world.ray=false;
    frame(true,false);
    assert(device.preview.same(socket) && !device.pin.valid() && net.links.size()==1);
    frame(false,false);
    // A different cable directly under the sight still wins over assist.
    auto east=post,west=post;
    east.body.at=world.pos+Vector3{4,-4,0};
    west.body.at=world.pos+Vector3{-4,-4,0};
    assert(net.connect(west,east,f.now));
    world.ray=true;
    click();
    world.ray=false;
    cut();
    assert(net.links.size()==1 && net.attached(socket));
    // An unfinished probe cannot start the winch on a previous cable.
    world.castStatus=1;
    for (int i=0;i<14;++i) frame(false,true);
    assert(!net.reeling && !net.reelArmed && !device.aim.clearMiss);
    frame(false,false);
    world.castStatus=2;
    world.ray=true;
    cut();
    assert(net.links.empty());

    mad::Span droop{{.45f,.48f},{.55f,.48f}};
    droop.sag=.02f;
    assert(droop.nearSight() && mad::cableDistance(droop,{})<.001f);
    droop.sag=0;
    // At 8 m the new rubber extends inside the cut tolerance even though
    // the centreline is outside it. The same alignment at 30 m misses.
    assert(droop.nearSight() && mad::cableDistance(droop,{})<mad::cutRadius);
    droop.nearA=droop.nearB=30;
    assert(!droop.nearSight() && mad::cableDistance(droop,{})>mad::cutRadius);
    assert(mad::cableDistance({{.52f,.47f},{.52f,.53f}},{})>mad::cutRadius);
    assert(std::isfinite(mad::cableDistance({{.1f,.2f},{.2f,.2f}},{})));
    assert(std::isinf(mad::cableDistance({{.5f,.5f,false},{.53f,.52f}},{})));

    // If the latest cable breaks before the hold threshold, the winch
    // must not start shortening its predecessor.
    world={};
    world.cablesEnabled=world.car=world.trailerExists=true;
    click();
    world.wall=true;
    click();
    world.wall=false;
    world.aimTrailer=true;
    frame(false,true);
    assert(net.reelArmed && net.links.size()==2);
    const float firstRest=net.links.front().spring.rest;
    world.trailerExists=false;
    for (int i=0;i<15;++i) frame(false,true);
    assert(net.links.size()==1 && net.nodes.size()==2 && !net.reeling && !device.pin.valid());
    assert(net.links[0].spring.rest==firstRest);
    frame(false,false);
    mad::clearKey=true;
    frame(true,true);
    assert(net.links.empty() && !device.pin.valid());
    mad::clearKey=false;
    frame(false,false);

    // Long chains and loops remain intact when a middle link is removed.
    mad::End anchor{};
    anchor.fixed=true;
    anchor.body.at=origin;
    for (int i=0;i<128;++i) {
        auto next=anchor;
        next.body.at.x+=(i<64 ? 1.f : -1.f);
        if (i==64) next.body.at.y+=2;
        assert(net.connect(anchor,next,f.now));
        anchor=next;
    }
    net.armReel();
    assert(!net.reelArmed && net.links.size()==128 && net.nodes.size()==129);
    frame(false,false);
    auto middle=net.nodes[64].end;
    assert(net.update(f,true,&middle,true));
    assert(net.links.size()==127 && net.nodes.size()==129);
    assert(net.links[64].a==65 && net.links[64].b==66);
    net={};

    // Large shared hub. Reallocation must preserve every node index.
    world={};
    world.car=world.cablesEnabled=true;
    auto first=mad::pick(player,camera(player));
    for (int i=0;i<128;++i) {
        anchor.body.at=world.pos+Vector3{1.f+i%16,-1.f-i/16,0};
        assert(net.connect(first,anchor,f.now));
        assert(!net.connect(anchor,first,f.now));
    }
    assert(net.links.size()==128 && net.nodes.size()==129 && world.activations==1);
    world.pos.y+=5;
    f.held=body;
    frame(false,false);
    assert(!world.writes && net.links.size()==128);
    f.held={};
    frame(false,false);
    assert(world.writes==1 && world.velocity.y<0);
    world.pos.y+=65;
    frame(false,false);
    assert(net.links.empty() && net.nodes.empty());
    world.pos=first.body.at;
    assert(net.connect(first,anchor,f.now));
    f.phase=melee::Phase::reset;
    assert(!device.tick(f,false) && net.links.empty() && net.nodes.empty());
#ifdef ZPEFM_COMBINED
    reloadHandler();
    assert(DllMain(&world,DLL_PROCESS_DETACH,nullptr));
    assert(!registeredScripts[0] && !registeredScripts[1] && !registeredKeys);
    std::puts("Combined plugin registration, input routing, reload and detach passed");
#else
    mad::unload();
#endif
    std::puts("MAD solo, shared wheel, towing, chains, ricochets, rebound cues, selective cutting, reeling and cleanup passed");
}
