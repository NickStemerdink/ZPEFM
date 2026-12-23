{
    // Test the same scan section coordinates sent to the game. A parked
    // object near one end cannot consume every cast towards a pedestrian.
    const mad::Band band({0,50,5},{20,50,5},0,false);
    assert(band.drop>.25f && band.radius==mad::bandRadius);
    // Two straight half-spans used to pass above the thin rubber.
    const mad::Band slack({0,0,0},{8,0,0},-1.2f,false);
    for (unsigned sample=0;sample<3;++sample) {
        const auto part=mad::Traffic::section(slack,sample);
        const auto middle=(part.a+part.b)*.5f;
        assert(length(slack.point(middle.x/8)-middle)<slack.radius);
    }
    for (unsigned i=0;i<99;++i) {
        const auto p=band.point((i+1)*.01f);
        assert(std::abs(band.nearest(p)-(i+1)*.01f)<.001f);
        bool covered=false;
        for (unsigned sample=0;sample<4;++sample) {
            const auto part=mad::Traffic::section(band,sample);
            const auto span=part.b-part.a;
            const auto u=std::clamp(dot(p-part.a,span)/dot(span,span),0.f,1.f);
            covered|=length(p-(part.a+span*u))<band.radius;
        }
        assert(covered);
    }
    mad::Span partial{{-1,.5f},{1,.5f}};
    partial.clip(band.a,band.b,[](Vector3 p){ return mad::Point{p.x*.1f-1,.5f}; },band.drop);
    assert(partial.visible() && std::abs(partial.from.z-band.point(.5f).z)<.005f);
    assert(length(partial.world(.5f)-band.point(.75f))<.025f);

    // Independent volume result with a tick of latency. Exercise the
    // real pending queue, including expiry around the game timer wrap.
    mad::Traffic queue;
    const auto start=UINT_MAX-25;
    const auto cast=[&](Vector3 a,Vector3 b,float radius) {
        assert(a.x>9 && b.x<16 && radius==mad::bandRadius);
        return 42;
    };
    assert(queue.submit(22,start,band,0,cast));
    unsigned replies=0;
    Hit hit{};
    hit.status=1;
    const auto read=[&](int handle) { assert(handle==42); return hit; };
    const auto accept=[&](uint64_t serial,const Hit& h,bool scout) {
        assert(serial==22 && h.id==body && !scout);
        ++replies;
    };
    queue.collect(start+20,read,accept);
    assert(!replies);
    hit.status=2;
    hit.hit[0]=1;
    hit.id=body;
    hit.point=band.point(.6f);
    queue.collect(start+40,read,accept);
    queue.collect(start+60,read,accept);
    assert(replies==1);
    assert(queue.submit(22,start,band,0,cast));
    queue.collect(start+140,read,accept);
    assert(replies==1);
    // The wider pass goes back through the same section at a higher
    // centreline. Mark it explicitly, even after a delayed game reply.
    const auto scoutCast=[&](Vector3 a,Vector3 b,float radius) {
        assert(a.x>b.x && radius>band.radius && a.z>band.point(a.x/20).z);
        assert(std::abs(a.z-radius-(band.point(a.x/20).z-band.radius))<.001f);
        return 42;
    };
    assert(queue.submit(22,start,band,1,scoutCast));
    queue.collect(start+40,read,[&](uint64_t serial,const Hit& h,bool scout) {
        assert(serial==22 && h.id==body && scout);
        ++replies;
    });
    assert(replies==2);

    // Walking along the band claims no hit cooldown. Crossing it at a
    // slow walk immediately afterwards should still trigger exactly once.
    world={};
    world.ped=true;
    world.pos={20,50,5};
    world.velocity={1,0,0};
    mad::End a{},b{};
    a.fixed=b.fixed=true;
    a.body.at={12,50,5};
    b.body.at={28,50,5};
    mad::Network net{};
    melee::Frame now{player,{},500,500,melee::Phase::holstered,0,0};
    assert(net.connect(a,b,now.now));
    const auto advance=[&] {
        world.pos=world.pos+world.velocity*.02f;
        now.now+=20;
        net.update(now,false);
    };
    advance();
    advance();
    assert(!world.knockouts && net.contacts.ready(body,now.now));
    world.velocity={0,.42f,0};
    for (int i=0;i<2 && !world.knockouts;++i) advance();
    assert(world.knockouts==1 && !world.steps && !world.writes);
    // Losing the link must not discard the pending health check.
    ENTITY::restores=0;
    ENTITY::health=10;
    world.ragdoll=true;
    net.links.clear();
    advance();
    assert(ENTITY::health==150 && ENTITY::restores==1);
    advance();
    assert(ENTITY::restores==1);
    ENTITY::restores=0;
    world={};
}
{
    // A single broad observation is all the game reports. Follow the
    // target through blind frames, without treating proximity as a hit.
    enum class Pass { walker, fast, parallel, above, retreat, player, cut, car, ragdoll };
    for (auto test : {Pass::walker,Pass::fast,Pass::parallel,Pass::above,Pass::retreat,
                      Pass::player,Pass::cut,Pass::car,Pass::ragdoll}) {
        world={};
        world.car=test==Pass::car;
        world.ped=!world.car;
        world.ray=false;
        world.pos={20,49.46f,world.car ? 5.f : 5.57f};
        world.velocity={0,world.car ? 24.f : test==Pass::fast ? 9.f : 1.4f,0};
        if (test==Pass::parallel) world.velocity={1.4f,0,0};
        if (test==Pass::retreat) world.velocity.y=-1.4f;
        if (test==Pass::above) world.pos.z=3.65f;
        if (world.car) world.pos.y=47.45f;
        mad::End a{},b{};
        a.fixed=b.fixed=true;
        a.body.at={12,50,5};
        b.body.at={28,50,5};
        mad::Network net{};
        melee::Frame now{player,{},UINT_MAX-60,1000,melee::Phase::holstered,0,0};
        assert(net.connect(a,b,now.now));
        Hit hit{};
        hit.hit[0]=1;
        hit.status=2;
        hit.id=body;
        hit.point={20,49.6f,5.25f};
        net.consider(net.links.front(),hit,now,{},true);
        assert(!net.links.front().impact.active() && !world.writes && !world.knockouts);
        if (test==Pass::cut) {
            net.links.clear();
            assert(net.connect(a,b,now.now)); // Same line, different identity.
        }
        if (test==Pass::player) world.otherPlayer=true;
        if (test==Pass::ragdoll) world.ragdoll=true;
        const unsigned delta=test==Pass::fast ? 80 : 20;
        for (int i=0;i<24;++i) {
            world.pos=world.pos+world.velocity*(delta*.001f);
            now.now+=delta;
            net.update(now,false);
            if (world.pos.y<49.69f && !world.car) assert(!world.knockouts);
        }
        const bool trip=test==Pass::walker || test==Pass::fast;
        assert(world.knockouts==unsigned(trip));
        if (world.car) assert(world.writes && world.velocity.y<-18);
        else assert(!world.writes);
    }
    world={};
}
