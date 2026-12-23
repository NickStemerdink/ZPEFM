void testDrag() {
    using namespace zpefm;
    using namespace sim;
    world={};
    world.ped=true;
    world.knockouts=0;
    Target person{body,world.key,Kind::person,world.pos};
    mad::Node prone{};
    prone.end.body=person;
    world.waistOffset={.15f,0,-.8f};
    prone.sampleSocket(true);
    assert(prone.hasWaist && std::abs(prone.socket().z-world.pos.z+.8f)<.001f);
    assert(prone.end.point().z==world.pos.z);
    world.waistOffset={0,0,9.f};
    prone.sampleSocket(true);
    assert(!prone.hasWaist && prone.socket().z==world.pos.z);
    world.waistOffset={};
    melee::Frame f{player,{},UINT_MAX-150,0,melee::Phase::holstered,0,0};

    // A real pull can move an upright person without a knockout, a health
    // change or a vertical step. Tiny stretches must leave them alone.
    for (float dt : {.008f,.02f,.06f}) {
        mad::Drag drag{};
        const auto count=world.steps;
        drag.apply(person,f,{},{25.f*dt,0,0},dt);
        assert(world.steps==count);
        drag.apply(person,f,{},{27.f*dt,0,12.f*dt},dt);
        assert(world.steps==count+1 && world.pos.x>person.at.x && world.pos.z==person.at.z);
        assert(!world.knockouts && !world.writes && !world.activations);
    }

    // A long pull across timer wrap must never escalate into a fall task.
    world={};
    world.ped=true;
    mad::Drag drag{};
    const Vector3 tug{0,-6,0};
    for (int i=0;i<100;++i) {
        auto updated=person;
        updated.at=world.pos;
        drag.apply(updated,f,{},tug,.02f);
        f.now+=20;
    }
    assert(!world.knockouts && !world.writes && world.steps==100 && !world.suspended);
    assert(person.at.y-world.pos.y>6.f && person.at.y-world.pos.y<7.1f);
    world={};
    world.ped=true;

    // Physics can start on a later tick. Apply a bounded impulse and
    // preserve momentum from other sources even above the towing limit.
    world.ragdoll=true;
    drag.apply(person,f,{},tug,.02f);
    assert(world.writes==1 && world.velocity.y<0 && length(world.velocity)<=1.11f);
    drag.apply(person,f,{0,-8.8f,0},tug,.02f);
    assert(world.writes==2 && std::abs(world.velocity.y+9.f)<.001f);
    drag.apply(person,f,{0,20,0},tug,.02f);
    assert(world.writes==3 && world.velocity.y>18.f && world.velocity.y<20.f);
    assert(!world.knockouts && !world.steps && !world.suspended);
    {
        const auto saved=world;
        const unsigned wakes=world.activations;
        mad::Drag resting{};
        resting.apply(person,f,{},tug,.02f);
        f.now+=20;
        resting.apply(person,f,{},tug,.02f);
        assert(world.activations==wakes+1);
        f.now+=1000;
        resting.apply(person,f,{},tug,.02f);
        assert(world.activations==wakes+2);
        world=saved;
    }

    for (bool ragdoll : {false,true}) {
        world.ragdoll=ragdoll;
        mad::Drag fresh{};
        f.held=body;
        fresh.apply(person,f,{},tug,.02f);
        f.held={};
        for (auto flag : {&world.mission,&world.attached,&world.otherPlayer,&world.secondary,
                          &world.rider,&world.animal}) {
            *flag=true;
            fresh.apply(person,f,{},tug,.02f);
            *flag=false;
        }
        auto self=person;
        self.id=player;
        fresh.apply(self,f,{},tug,.02f);
        fresh.apply(person,f,{},tug,0.f);
        fresh.apply(person,f,{},tug,.1f);
        fresh.apply(person,f,{},{},.02f);
        fresh.apply(person,f,{},{std::numeric_limits<float>::quiet_NaN(),0,0},.02f);
        assert(!world.knockouts && world.writes==3 && !world.steps);
    }
    // A fast sideways pass must not unlock launch braking, and a weak
    // spring may not deliver more than its requested impulse.
    world.ragdoll=true;
    drag.apply(person,f,{90,12,0},tug,.02f);
    assert(world.velocity.x==90.f && std::abs(world.velocity.y-10.9f)<.001f);
    drag.apply(person,f,{0,blastSpeed,0},{0,-.5f,0},.02f);
    assert(world.velocity.y==blastSpeed-.5f);

    // A pinned person stays under ZPEFM control while held. Release a
    // full-speed shot away from the anchor and let the cable pull it back.
    world={};
    world.ped=world.ragdoll=true;
    mad::Network net{};
    mad::End anchor{};
    anchor.fixed=true;
    anchor.body.at=world.pos-Vector3{0,8,0};
    assert(net.connect(anchor,mad::End{person},f.now));
    f.held=body;
    world.pos.y+=.4f;
    f.now+=20;
    net.update(f,false);
    assert(!world.writes && net.links.size()==1);
    f.held={};
    world.velocity.y=blastSpeed;
    float peak=0.f;
    for (int step=0;step<50;++step) {
        const auto speed=length(world.velocity);
        world.pos=world.pos+world.velocity*.02f;
        f.now+=20;
        net.update(f,false);
        assert(net.links.size()==1 && !world.knockouts);
        assert(length(world.velocity)<=std::max(9.f,speed)+.001f);
        peak=std::max(peak,world.pos.y-person.at.y);
    }
    assert(peak>30.f && peak<Spring::breakStretch && world.velocity.y<0);

    // Two pedestrians linked at the observed 3.58 m separation start walking
    // in opposite directions. Test both click orders and a blocked path.
    for (bool reverse : {false,true}) for (bool blocked : {false,true})
    for (int fps : {25,50,100}) {
        world={};
        world.ped=world.followerExists=world.followerUpright=true;
        world.obstruction=blocked;
        world.frameTime=1.f/fps;
        world.followerPosition=world.pos-Vector3{0,3.58f,0};
        const mad::End other{{follower,model(follower),Kind::person,world.followerPosition}};
        net={};
        assert(reverse ? net.connect(other,{person},f.now) : net.connect({person},other,f.now));
        assert(!world.activations && !world.scenarioExits);
        const auto restores=ENTITY::restores;
        const int initial=ENTITY::health;
        for (int step=0;step<fps*2;++step) {
            if (step==fps/2) {
                assert(!world.steps && !world.writes && !world.followerWrites);
                world.velocity.y=2.f;
                world.followerVelocity.y=-2.f;
            }
            world.pos=world.pos+world.velocity*world.frameTime;
            world.followerPosition=world.followerPosition+world.followerVelocity*world.frameTime;
            f.now+=1000/fps;
            net.update(f,false);
            assert(net.links.size()==1 && !world.knockouts && !world.activations);
            assert(!world.writes && !world.followerWrites && !world.suspended);
            assert(ENTITY::health==initial && ENTITY::restores==restores);
        }
        assert(blocked ? !world.steps : world.steps>0 && length(world.pos-world.followerPosition)<4.5f);
    }

    // Both click orders must behave alike. A pedestrian walking away,
    // suspended in the grip or launched at full power cannot start a car.
    for (bool reverse : {false,true}) {
        const auto connect=[&] {
            world={};
            world.ped=world.trailerExists=true;
            world.trailerPosition=world.pos+Vector3{0,8,0};
            mad::End car{{trailer,model(trailer),Kind::vehicle,world.trailerPosition}};
            net={};
            assert(reverse ? net.connect(car,{person},f.now) : net.connect({person},car,f.now));
        };
        const auto advance=[&] {
            world.pos=world.pos+world.velocity*.02f;
            world.trailerPosition=world.trailerPosition+world.trailerVelocity*.02f;
            f.now+=20;
            net.update(f,false);
            assert(net.links.size()==1);
        };
        connect();
        world.velocity.y=-2.f;
        for (int i=0;i<20;++i) advance();
        assert(!world.knockouts && !world.trailerWrites);
        f.held=body;
        for (int i=0;i<5;++i) advance();
        assert(!world.trailerWrites && !world.writes);
        f.held={};
        world.ragdoll=true;
        world.velocity.y=-blastSpeed;
        for (int i=0;i<50;++i) advance();
        assert(!world.trailerWrites && world.velocity.y>0);

        // The moving vehicle loses a small fraction of its speed while
        // the passenger catches up. The ordinary 9 m/s cap would leave
        // the person behind and eventually break the cable.
        for (float speed : {20.f,110.f}) {
            connect();
            world.ragdoll=true;
            world.trailerVelocity.y=speed;
            for (int i=0;i<45;++i) advance();
            assert(world.trailerVelocity.y<speed && world.trailerVelocity.y>.94f*speed);
            assert(std::abs(world.velocity.y-world.trailerVelocity.y)<.2f);
        }
    }

    // Let the real cable solver propagate a shot through a moving object,
    // a second person, and a chain behind a vehicle. No simulated collisions.
    for (int fps : {25,50,100}) for (bool reverse : {false,true}) for (bool wave : {false,true})
    for (auto source : {Kind::object,Kind::person,Kind::vehicle}) {
        world={};
        world.frameTime=1.f/fps;
        world.ped=world.ragdoll=source!=Kind::object;
        world.trailerExists=source==Kind::vehicle;
        world.followerExists=true;
        world.trailerPosition=world.pos+Vector3{0,4,0};
        const mad::End tail{{follower,model(follower),Kind::person,world.followerPosition}};
        const mad::End middle{{body,model(body),world.ped ? Kind::person : Kind::object,world.pos}};
        const mad::End car{{trailer,model(trailer),Kind::vehicle,world.trailerPosition}};
        net={};
        if (reverse && world.trailerExists) assert(net.connect(car,middle,f.now));
        assert(reverse ? net.connect(middle,tail,f.now) : net.connect(tail,middle,f.now));
        if (!reverse && world.trailerExists) assert(net.connect(middle,car,f.now));
        const auto count=net.links.size();
        const auto launch=wave ? pulse::launchVelocity({0,1,0},1.f,{0,1,0},1.f,world.trailerExists)
                               : Vector3{0,world.trailerExists ? vehicleBlastSpeed : blastSpeed,0};
        if (world.trailerExists) world.trailerVelocity=launch;
        else world.velocity=launch;
        for (int step=0;step<fps*3/5;++step) {
            const auto writes=world.followerWrites;
            world.pos=world.pos+world.velocity*world.frameTime;
            world.followerPosition=world.followerPosition+world.followerVelocity*world.frameTime;
            world.trailerPosition=world.trailerPosition+world.trailerVelocity*world.frameTime;
            f.now+=1000/fps;
            net.update(f,false);
            assert(world.followerWrites-writes<=1);
            assert(net.links.size()==count);
        }
        assert(world.followerPosition.y-tail.body.at.y>15.f);
        assert(!world.knockouts && !world.steps);
    }

    // Fire one person after releasing a grip. Two others must follow,
    // whether both are tied to the lead or the last is tied to the middle.
    for (bool chain : {false,true}) for (bool reverse : {false,true})
    for (int fps : {25,50,100}) for (float speed : {41.4f,80.9f,blastSpeed}) {
        world={};
        world.frameTime=1.f/fps;
        world.ped=world.trailerExists=world.trailerIsPerson=world.followerExists=true;
        world.trailerPosition=world.pos+Vector3{0,4,0};
        if (!chain) {
            world.pos.x-=2;
            world.followerPosition=world.pos+Vector3{4,0,0};
        }
        net={};
        const mad::End lead{{trailer,model(trailer),Kind::person,world.trailerPosition}};
        const mad::End middle{{body,model(body),Kind::person,world.pos}};
        const mad::End last{{follower,model(follower),Kind::person,world.followerPosition}};
        const auto& anchor=chain ? middle : lead;
        if (reverse) {
            assert(net.connect(last,anchor,f.now));
            assert(net.connect(middle,lead,f.now));
        } else {
            assert(net.connect(lead,middle,f.now));
            assert(net.connect(anchor,last,f.now));
        }
        f.held=trailer;
        f.now+=1000/fps;
        net.update(f,false);
        assert(!world.trailerWrites);
        f.held={};
        world.trailerVelocity.y=speed;
        for (int step=0;step<fps;++step) {
            const auto writes=world.writes, tailWrites=world.followerWrites, headWrites=world.trailerWrites;
            world.ragdoll=step>=fps/5;
            world.pos=world.pos+world.velocity*world.frameTime;
            world.followerPosition=world.followerPosition+world.followerVelocity*world.frameTime;
            world.trailerPosition=world.trailerPosition+world.trailerVelocity*world.frameTime;
            f.now+=1000/fps;
            net.update(f,false);
            assert(net.links.size()==2);
            assert(world.writes-writes<=1 && world.followerWrites-tailWrites<=1 &&
                   world.trailerWrites-headWrites<=1);
        }
        // All three should advance well beyond the initial four-metre spacing.
        // A shared full shot should carry both followers past the walking cap.
        const float minimum=speed==blastSpeed ? 20.f : 6.f;
        assert(world.pos.y-middle.body.at.y>minimum);
        assert(world.followerPosition.y-last.body.at.y>minimum);
        assert(!world.knockouts);
    }

#ifdef ZPEFM_COMBINED
    // The launcher requests the fall while the gripped cable is already
    // stretched. MAD runs before the pending throw on every subsequent tick.
    for (bool stretched : {false,true}) {
        world={};
        world.ped=world.followerExists=true;
        auto& shared=mad::device.net;
        shared={};
        const mad::End tail{{follower,model(follower),Kind::person,world.followerPosition}};
        assert(shared.connect({person},tail,f.now));
        if (stretched) world.pos.y+=1.2f;
        f.held=body;
        f.now+=20;
        shared.update(f,false);
        f.held={};
        Flights flights{};
        auto lead=person;
        lead.at=world.pos;
        flights.launch(lead,{0,blastSpeed,0},f.now);
        assert(flights.count==1 && world.knockouts==1);
        for (int step=0;step<40;++step) {
            world.ragdoll=step>=5;
            if (step<13) world.followerVelocity={}; // Ignore the first 140 ms of pull.
            world.pos=world.pos+world.velocity*.02f;
            world.followerPosition=world.followerPosition+world.followerVelocity*.02f;
            f.now+=20;
            shared.update(f,false);
            flights.advance(player,camera(player),f.now);
            assert(shared.links.size()==1);
            assert(world.knockouts==1);
        }
        assert(!flights.count && world.followerPosition.y-tail.body.at.y>15.f);
        shared={};
    }
#endif

    // Physics can ignore velocity for several frames after a knockdown.
    // Even a full vehicle launch must leave room for the delayed handoff.
    for (bool dead : {false,true}) for (int delay : {0,12}) {
        world={};
        world.ped=world.trailerExists=true;
        world.bodyDead=dead;
        world.trailerPosition=world.pos+Vector3{0,3.48f,0};
        mad::End car{{trailer,model(trailer),Kind::vehicle,world.trailerPosition}};
        net={};
        assert(net.connect({person},car,f.now));
        const auto initial=world.activations;
        world.trailerVelocity.y=vehicleBlastSpeed;
        for (int step=0;step<40;++step) {
            if (step<delay) world.velocity={};
            world.ragdoll=!dead && step>=delay;
            world.pos=world.pos+world.velocity*.02f;
            world.trailerPosition=world.trailerPosition+world.trailerVelocity*.02f;
            f.now+=20;
            net.update(f,false);
            assert(net.links.size()==1);
        }
        assert(world.pos.y-person.at.y>10.f);
        assert(world.trailerVelocity.y>0 && world.trailerVelocity.y<=vehicleBlastSpeed);
        assert(world.activations==initial+1);
        assert(!world.knockouts);
        assert(!world.steps && !world.suspended);
    }

    // Even an upright follower can move under a fast tow without a fall.
    // Normal AI movement, sideways travel and old tow samples stay capped.
    {
        world={};
        world.ped=world.trailerExists=true;
        world.trailerPosition=world.pos+Vector3{0,4,0};
        mad::End car{{trailer,model(trailer),Kind::vehicle,world.trailerPosition}};
        net={};
        assert(net.connect(car,{person},f.now));
        world.trailerVelocity.y=vehicleBlastSpeed;
        for (int step=0;step<30;++step) {
            world.pos=world.pos+world.velocity*.02f;
            world.trailerPosition=world.trailerPosition+world.trailerVelocity*.02f;
            f.now+=20;
            net.update(f,false);
            assert(net.links.size()==1);
        }
        assert(!world.knockouts && world.writes && !world.steps);
        assert(world.pos.y-person.at.y>15.f);
        world.trailerVelocity={100,0,0};
        world.trailerPosition.x+=2;
        world.pos.x+=2;
        world.velocity={};
        f.now+=20;
        net.update(f,false);
        assert(net.links.size()==1 && length(world.velocity)==0);
    }

    // A settled ground animation is distinct from an active ragdoll.
    // One small step can wake it. A wall, slack or a held actor vetoes it.
    for (bool blocked : {false,true}) {
        world={};
        world.ped=true;
        world.obstruction=blocked;
        mad::Drag ground{};
        ground.apply(person,f,{},{0,-.01f,0},.02f,true);
        f.held=body;
        ground.apply(person,f,{},tug,.02f,true);
        f.held={};
        assert(!world.steps && !world.knockouts);
        ground.apply(person,f,{},tug,.02f,true);
        f.now+=20;
        ground.apply(person,f,{},tug,.02f,true);
        assert(world.steps==(blocked ? 0u : 2u) && !world.knockouts);
        if (!blocked) assert(std::abs(world.pos.y-person.at.y+.04f)<.001f);
    }

    // A crossing by a free bystander is separate from attaching an NPC.
    for (bool delayed : {false,true}) {
        world={};
        world.ped=true;
        ENTITY::health=110;
        mad::Trips trips{};
        assert(trips.start(person,f,tug));
        f.now+=20;
        ENTITY::health=delayed ? 110 : 10;
        trips.settle(f);
        assert(trips.pending[0].before==110);
        world.ragdoll=true;
        ENTITY::health=10;
        f.now+=20;
        trips.settle(f);
        assert(!trips.pending[0].before && ENTITY::health==110);
    }

    // Only the first live transition to ragdoll at the task's sentinel
    // value is compensated. Leave later damage and unrelated peds alone.
    for (unsigned scenario=0;scenario<8;++scenario) {
        world={};
        world.ped=true;
        ENTITY::health=110;
        ENTITY::restores=0;
        mad::Trips target{};
        assert(target.start(person,f,tug));
        assert(world.knockouts==1);
        target.settle(f);
        assert(!ENTITY::restores);
        f.now+=scenario==1 ? 160 : 20;
        ENTITY::health=scenario==2 ? 80 : 10;
        world.ragdoll=scenario!=3;
        world.key+=scenario==4;
        world.mission=scenario==5;
        world.rider=scenario==6;
        if (scenario==7) f.held=body;
        target.settle(f);
        const bool confirmed=!scenario || scenario==7;
        assert(ENTITY::restores==unsigned(confirmed));
        if (confirmed) assert(ENTITY::health==110);
        ENTITY::health=10;
        target.settle(f);
        assert(ENTITY::health==10);
    }
    ENTITY::health=150;
    ENTITY::restores=0;
    world={};
}
