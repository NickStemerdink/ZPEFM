void testPlayerSpring() {
    using namespace zpefm;
    using namespace zpefm::mad;
    using namespace sim;
    world={};
    world.cablesEnabled=true;
    Network net;
    melee::Frame f{player,{},500,500,melee::Phase::holstered,0,0};
    End a{},b{};
    a.fixed=b.fixed=true;
    a.body.at=origin+Vector3{-3,0,0};
    b.body.at=origin+Vector3{3,0,0};
    assert(net.connect(a,b,f.now));
    const auto step=[&](float x,float y,bool visible=true,const End* remove=nullptr,unsigned ms=20) {
        f.now+=ms;
        const auto pos=origin+Vector3{x,y,0};
        const View view{pos,eye,{0,1,0}};
        drawing::reset();
        lastNudge={};
        return net.update(f,visible,remove,remove!=nullptr,{},nullptr,&view);
    };
    nudges=0;
    step(0,-.37f);
    step(0,-.26f);
    assert(net.walker.serial && !nudges && net.links[0].count==2);
    step(.01f,-.10f);
    assert(nudges==1 && lastNudge.y<0 && !lastNudge.z);
    assert(std::abs(lastNudge.x)<.001f);
    assert(net.links[0].spans[0].to.y>origin.y+.05f);
    step(.01f,-.10f,true,nullptr,0);
    assert(nudges==1);
    step(.05f,-.21f,false);
    assert(!net.walker.serial && nudges==1);
    step(0,-.37f);
    PED::airborne=true;
    step(0,-.25f);
    PED::airborne=false;
    assert(!net.walker.serial);
    step(0,-.37f);
    world.inCar=true;
    step(0,-.25f);
    world.inCar=false;
    assert(!net.walker.serial);
    step(0,-.38f);
    step(0,-.26f);
    assert(net.walker.serial);
    assert(step(0,-.10f,true,&a));
    assert(net.links.empty() && nudges==1 && !world.knockouts);
    step(0,-.24f);
    assert(!net.walker.ready);
    assert(net.connect(a,b,f.now));
    step(0,-.36f);
    step(0,-.26f);
    assert(net.walker.serial);
    world.obstruction=true;
    step(0,-.10f);
    assert(nudges==2 && !net.walker.serial);
    world.obstruction=false;

    // Apply real forward travel *every* frame, including after the kick.
    // Test both sides and irregular frame pacing around the logged 4.52 m/s.
    for (const float speed : {.35f,2.f,4.52f,7.f}) for (const float sign : {-1.f,1.f})
    for (const unsigned ms : {0u,8u,16u,33u,50u,80u}) {
        net.walker={};
        float y=.43f*sign;
        float closest=1,furthest=0;
        unsigned since=0;
        step(0,y);
        for (unsigned i=0,total=0;total<2400;++i) {
            constexpr unsigned varying[]={16,29,39,48,31,20};
            const unsigned dt=ms ? ms : varying[i%6];
            total+=dt;
            const float distance=speed*dt*.001f;
            y-=sign*distance;
            step(0,y,true,nullptr,dt);
            assert(std::abs(lastNudge.x)<.0001f && lastNudge.z==0);
            assert(lastNudge.y*sign>=0 && length(lastNudge)<distance+.101f);
            y+=lastNudge.y;
            assert(sign*y>.09f);
            if (!net.walker.serial) { assert(!since); continue; }
            if (!since) since=net.walker.began;
            assert(since==net.walker.began);
            const auto age=f.now-since;
            if (age<150) closest=std::min(closest,sign*y);
            if (age>=150 && age<400) furthest=std::max(furthest,sign*y);
            if (age>500 && speed>1.f) assert(std::abs(sign*y-.1975f)<.002f);
        }
        assert(since && furthest>closest+.045f);
        // Back away without any correction. An immediate second approach
        // must still collide, even before the old cooldown elapsed.
        for (int i=0;i<5;++i) {
            y+=.06f*sign;
            step(0,y);
            assert(!length(lastNudge));
        }
        assert(!net.walker.serial);
        step(0,.29f*sign);
        step(0,.13f*sign);
        assert(net.walker.serial && net.walker.began!=since);
    }

    // Repeat an identical transform after each correction, as the game
    // sometimes does while the player is still walking forward.
    net.walker={};
    step(0,-.35f);
    float pushing=-.35f;
    for (unsigned i=0;i<60;++i) {
        if (i%2==0) pushing+=.095f;
        step(0,pushing);
        pushing+=lastNudge.y;
        if (i>24) assert(std::abs(pushing+.1975f)<.002f);
    }
    for (unsigned i=0;i<20;++i) {
        step(0,pushing);
        pushing+=lastNudge.y;
    }
    assert(std::abs(pushing+.2725f)<.002f);

    // Follow the moving contact point and let the player walk round an end.
    net.walker={};
    step(0,-.35f);
    step(0,-.25f);
    float y=-.25f;
    for (int i=1;i<=35;++i) {
        step(.10f*i,y);
        assert(std::abs(lastNudge.x)<.0001f);
        y+=lastNudge.y;
        if (i==20) assert(net.walker.serial && net.walker.contact.u>.8f);
    }
    assert(!net.walker.serial);
    step(3.5f,-.02f);
    step(3.5f,.2f);
    assert(!net.walker.serial && !length(lastNudge));

    // Vehicle transforms may repeat despite nonzero reported speed.
    // They still describe real geometry, but must not overwrite momentum.
    world.car=true;
    world.pos=b.body.at;
    world.velocity={2,0,0};
    net={};
    End car{Target{body,world.key,Kind::vehicle,world.pos}};
    assert(net.connect(a,car,f.now));
    step(0,-.38f);
    step(0,-.17f);
    assert(!net.nodes[1].ready && net.nodes[1].tracked && net.walker.serial);
    world.pos.y+=.04f;
    step(0,-.065f);
    assert(net.walker.serial && lastNudge.y<0);
    PED::airborne=true;
    step(0,-.08f);
    assert(!net.walker.serial && !length(lastNudge));
    PED::airborne=false;
    world={};
    drawing::reset();
}
