{
    // Two 16 m barriers are 15 m apart. The traffic rays never see the car.
    // Each new contact must follow the actual outgoing flight of the last one.
    enum class Interrupt { none, grab, mission };
    const auto ricochet=[](unsigned ms,Interrupt interrupt) {
        world={};
        world.car=true;
        world.ray=false;
        world.pos={20,48,5};
        world.velocity={0,150,0};
        mad::Network ropes{};
        melee::Frame now{player,body,1000,1000,melee::Phase::equipped,0,0};
        for (float y : {50.f,35.f}) {
            mad::End a{},b{};
            a.fixed=b.fixed=true;
            a.body.at={12,y,5};
            b.body.at={28,y,5};
            assert(ropes.connect(a,b,now.now));
        }
        ropes.update(now,false);
        assert(!world.writes);
        now.held={};
        unsigned bounces=0;
        float speed=world.velocity.y;
        bool engaged=false;
        for (unsigned elapsed=0;elapsed<3000;elapsed+=ms) {
            world.pos=world.pos+world.velocity*(ms*.001f);
            now.now+=ms;
            now.wall+=ms;
            const auto writes=world.writes;
            ropes.update(now,false);
            assert(world.writes-writes<=1 && ropes.links.size()==2);
            const auto expected=bounces%2;
            assert(!ropes.links[1-expected].impact.active());
            const bool active=ropes.links[expected].impact.active();
            if (active && !bounces) {
                const auto bend=ropes.links[0].impact.bend();
                assert(std::abs(bend.y-world.pos.y)<.01f);
                assert(bend.y<55.3f);
            }
            if (bounces==1 && interrupt!=Interrupt::none) {
                assert(!active && world.writes==writes);
                if (world.pos.y<32.f) return; // Crossed the second barrier under protection.
            }
            if (engaged && !active) {
                assert(expected ? world.velocity.y>0 : world.velocity.y<0);
                assert(std::abs(world.velocity.y)<speed);
                speed=std::abs(world.velocity.y);
                if (++bounces==3) return;
                if (interrupt==Interrupt::grab) now.held=body;
                if (interrupt==Interrupt::mission) world.mission=true;
            }
            engaged=active;
        }
        assert(false && "The car did not complete the expected ricochet sequence");
    };
    for (unsigned ms : {16u,25u,40u}) {
        ricochet(ms,Interrupt::none);
        ricochet(ms,Interrupt::grab);
        ricochet(ms,Interrupt::mission);
    }

    // Let ZPEFM keep the slot and its charging sound. Only an actual
    // release should sound a cable, and the short vibration must decay
    // between stationary fittings without writing extra forces.
    const auto feedback=[](float speed,float y,bool grab) {
        world={};
        world.car=true;
        world.ray=false;
        world.pos={20,y-1,5};
        world.velocity={0,speed,0};
        world.cue="CHARGE";
        mad::Device subject{};
        mad::reboundAudio.stop();
        melee::Frame now{player,body,1000,1000,melee::Phase::equipped,0,0};
        mad::End a{},b{};
        a.fixed=b.fixed=true;
        a.body.at={12,y,5};
        b.body.at={28,y,5};
        assert(subject.net.connect(a,b,now.now));
        assert(!subject.tick(now,true));
        now.held={};
        unsigned released=0, writes=0;
        float stretch=0, low=0, high=0, lift=0;
        for (int i=0;i<55;++i) {
            drawing::reset();
            world.pos=world.pos+world.velocity*.02f;
            now.now+=20;
            now.wall+=20;
            assert(!subject.tick(now,true));
            const auto& cable=subject.net.links.front();
            assert(world.cue=="CHARGE" && !world.mouseBlocked);
            if (cable.impact.active()) {
                assert(!released && !mad::reboundAudio.softCount && !mad::reboundAudio.hardCount);
                if (grab) now.held=body;
                if (cable.count==2) stretch=std::max(stretch,cable.spans[0].to.y-y);
            } else if (!released && world.velocity.y<0) {
                assert(!grab && (subject.net.strike>0)==(y==50.f));
                released=now.now;
                writes=world.writes;
            } else if (released) {
                assert(world.writes==writes);
                if (cable.count==2) {
                    assert(length(cable.spans[0].from-a.body.at)<.001f);
                    assert(length(cable.spans[1].to-b.body.at)<.001f);
                    const float offset=cable.spans[0].to.y-y;
                    lift=std::max(lift,cable.spans[0].to.z-5.f);
                    low=std::min(low,offset);
                    high=std::max(high,offset);
                }
            }
        }
        assert(subject.net.links.front().count==1);
        assert(world.writes && (grab || world.velocity.y<0));
        if (speed>=45.f && !grab) {
            assert(stretch>4.f && low<-.3f && high>.1f && lift>.1f);
            assert(low>=-.79f && high<=.79f);
        }
        return std::pair{mad::reboundAudio.softCount,mad::reboundAudio.hardCount};
    };
    assert((feedback(6,50,false)==std::pair{0u,0u}));
    assert((feedback(20,50,false)==std::pair{1u,0u}));
    assert((feedback(150,50,false)==std::pair{0u,1u}));
    assert((feedback(150,50,true)==std::pair{0u,0u}));
    assert((feedback(150,90,false)==std::pair{0u,0u}));
    // Keep a burst of simultaneous strikes quiet even across timer wrap.
    mad::Device cluster{};
    cluster.net.strike=45;
    cluster.soundRebound(UINT_MAX-75u);
    cluster.soundRebound(48);
    assert(mad::reboundAudio.hardCount==1);
    cluster.net.strike=9;
    cluster.soundRebound(49);
    assert(mad::reboundAudio.softCount==1);
    mad::reboundAudio.stop();
    drawing::reset();
    world={};
}
