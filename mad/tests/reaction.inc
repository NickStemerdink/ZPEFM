void testReactions() {
    using namespace zpefm;
    using namespace sim;
    using reactionTest::host;
    const auto savedWorld=world;
    const auto savedHost=host;
    world={};
    world.ped=true;
    host={};
    const Target person{body,world.key,Kind::person,world.pos};
    melee::Frame f{player,{},0xffffff80u,0,melee::Phase::equipped,0,0};
    mad::Reactions gestures{};
    bool linked=true;
    auto advance=[&](unsigned dt) {
        f.now+=dt;
        gestures.tick(f,[&](const Target& t){ return linked && t.id==body; });
    };

    // A pin followed by a link at the same endpoint requests one gesture.
    gestures.pin(person,f);
    gestures.pin(person,f);
    advance(180);
    assert(host.requests==1 && !host.plays && unsigned(host.dict)==0x3AF55C24u);
    host.loaded=true;
    advance(20);
    assert(host.plays==1 && unsigned(host.clip)==0x2EAEE3E2u && !host.releases);
    host.on=true;
    advance(20);
    assert(!host.stops);
    world.ragdoll=true;
    advance(20);
    assert(host.stops==1 && host.releases==1 && !world.knockouts);
    world.ragdoll=false;
    gestures.pin(person,f);
    assert(host.requests==1);
    advance(5000);
    host.male=true;
    gestures.pin(person,f);
    assert(host.requests==2 && unsigned(host.dict)==0x87E866D8u);
    advance(16);
    assert(host.plays==2);
    advance(510); // The game declined the clip. Never retry every frame.
    assert(host.releases==2 && host.plays==2 && host.stops==1);
    gestures.reset();
    assert(host.releases==2);

    // Neither a delayed dictionary nor a reused handle may start a stale clip.
    for (unsigned scenario=0;scenario<10;++scenario) {
        world={};
        host={};
        world.ped=true;
        linked=true;
        f.held={};
        f.phase=melee::Phase::equipped;
        gestures.pin(person,f);
        assert(host.requests==1);
        switch (scenario) {
            case 0: linked=false; break;
            case 1: world.key++; break;
            case 2: f.held=body; break;
            case 3: host.combat=true; break;
            case 4: host.flee=true; break;
            case 5: world.mission=true; break;
            case 6: world.rider=true; break;
            case 7: f.phase=melee::Phase::reset; break;
            case 8: f.phase=melee::Phase::wheel; break;
            case 9: advance(701); break;
        }
        host.loaded=true;
        advance(20);
        gestures.reset();
        assert(!host.plays && !host.stops && host.releases==1);
    }
    host={};
    world={};
    world.ped=true;
    host.shoot=true;
    gestures.pin(person,f);
    assert(!host.requests);
    world=savedWorld;
    host=savedHost;
}
