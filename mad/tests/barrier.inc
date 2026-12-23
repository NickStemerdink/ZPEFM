{
    // Match breakable streetlights without promoting protected scenery.
    world={};
    world.staticPhysics=true;
    world.key=0x6EF495CAE5017FD8ull;
    world.pos.z+=4.f;
    auto pole=mad::pick(player,camera(player));
    assert(pole.fixed && pole.body.at.z==world.pos.z && !world.activations);
    world.key=0xC804B8D2DBF7A92Full;
    assert(mad::pick(player,camera(player)).fixed);
    world.key=0xC43975FF03066534ull; // A map pole has a model but no object type.
    world.aimTrailer=world.trailerExists=true;
    assert(!ENTITY::IS_ENTITY_AN_OBJECT(trailer));
    assert(mad::pick(player,camera(player)).fixed);
    world.mission=true;
    assert(!mad::pick(player,camera(player)).valid());

    mad::Rebound spring{};
    assert(!spring.begin({10,0,0},{25,0,0}));
    for (float speed : {1.f,12.f,50.f,150.f}) {
        assert(spring.begin({10,0,0},{5,speed,0}));
        auto incoming=spring.velocity(0);
        auto slowed=spring.velocity(.5f*spring.duration);
        auto outgoing=spring.velocity(spring.duration);
        assert(incoming.x==5 && incoming.y==speed && std::abs(slowed.y)<speed*.1f);
        assert(outgoing.x==5 && outgoing.y<-.8f*speed && length(outgoing)<length(incoming));
    }

    mad::Network span;
    mad::End a{},b{};
    a.fixed=b.fixed=true;
    a.body.at={12,50,5};
    b.body.at={28,50,5};
    melee::Frame now{player,{},0,0,melee::Phase::holstered,0,0};
    auto step=[&](unsigned ms=20) {
        now.now+=ms;
        now.wall+=ms;
        span.update(now,false);
    };
    auto prepare=[&]() {
        world={};
        world.car=true;
        world.velocity={0,15,0};
        span={};
        assert(span.connect(a,b,now.now));
    };
    prepare();
    step();
    assert(span.links[0].impact.active());
    for (int i=0;i<16;++i) {
        world.pos=world.pos+world.velocity*.02f;
        step();
    }
    assert(world.velocity.y<-11 && !span.links[0].impact.active());
    // At 25 fps the visual bend must follow the current contact point,
    // even when a fast vehicle has moved six metres since the last frame.
    prepare();
    world.velocity={0,150,0};
    step();
    const auto contact=span.links.front().impact.contact;
    world.pos.y+=6.f;
    now.now+=40;
    now.wall+=40;
    span.update(now,true);
    const auto& caught=span.links.front();
    assert(caught.impact.active() && caught.count==2 && world.writes==1);
    assert(length(caught.spans[0].to-(contact+Vector3{0,6,0}))<.001f);
    assert(length(caught.spans[0].to-caught.spans[1].from)<.001f);
    assert(!caught.spans[0].fittingB && !caught.spans[1].fittingA);
    prepare();
    step();
    world.mission=true;
    step();
    assert(!world.writes && !span.links[0].impact.active());
    prepare();
    world.car=false;
    world.ped=true;
    world.velocity.y=1.5f;
    step();
    world.pos.y+=.03f;
    step();
    assert(world.knockouts==1 && !world.steps && !world.suspended);
    for (int i=0;i<12;++i) step();
    assert(world.knockouts==1);

    // The first click on an approaching person excludes them even if the
    // previous frame already identified a possible crossing of another band.
    prepare();
    world.car=false;
    world.ped=true;
    world.velocity.y=1.5f;
    step();
    world.pos.y+=.03f;
    const mad::End pinned{{body,model(body),Kind::person,world.pos}};
    now.now+=20;
    span.update(now,false,nullptr,false,{},&pinned);
    assert(!world.knockouts && !world.steps && !span.freeBody(body,now,{}));
    step();
    assert(span.freeBody(body,now,{}));

    prepare();
    world.car=false;
    world.ped=true;
    world.velocity={1.5f,0,0};
    step();
    world.pos.x+=.03f;
    step();
    assert(!world.knockouts && !world.steps);
    mad::Contacts contacts{};
    for (unsigned i=1;i<=32;++i) assert(contacts.take({i,i},0));
    assert(!contacts.take({33,33},100) && !contacts.take({1,1},200));
    assert(contacts.take({1,1},1000));

    // Low frame rate. The game ray never sees the projectile itself.
    for (float height : {0.f,3.f}) {
        prepare();
        world.ray=false;
        world.pos.y=47;
        world.pos.z+=height;
        world.velocity.y=150;
        now.held=body;
        step();
        now.held={};
        world.pos.y+=6.f;
        step(40);
        for (int i=0;i<10;++i) {
            world.pos=world.pos+world.velocity*.02f;
            step();
        }
        if (height==0) assert(world.writes && world.velocity.y<-120.f);
        else assert(!world.writes);
    }
    // A held body remains under gravity-gun control. Grabbing mid-rebound
    // also cancels all remaining impulse writes.
    prepare();
    now.held=body;
    step();
    assert(!span.links[0].impact.active() && !world.writes);
    now.held={};
    step();
    now.held=body;
    step();
    assert(!span.links[0].impact.active() && !world.writes);
    world={};
}
