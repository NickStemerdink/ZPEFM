void testAim() {
    using namespace zpefm;
    using namespace sim;
    world={};
    mad::Aim aim{};
    const auto view=camera(player);
    auto sample=[&](unsigned now) { return aim.update(player,view,now); };

    // Follow the same person briefly after a miss, even across timer wrap.
    // Sampling the retained point must not renew its lifetime.
    world.ped=true;
    assert(sample(UINT_MAX-60).body.id==body);
    assert(aim.center.body.id==body);
    world.ray=false;
    world.pos.x+=.22f;
    assert(sample(0).body.at.x==world.pos.x);
    assert(!aim.center.valid());
    assert(sample(79).body.id==body && !sample(80).valid());

    for (int reason=0;reason<11;++reason) {
        world={};
        world.ped=true;
        assert(sample(100).body.id==body);
        world.ray=false;
        switch (reason) {
            case 0: world.key++; break;
            case 1: world.mission=true; break;
            case 2: world.rider=true; break;
            case 3: world.pos.y=eye.y-1; break;
            case 4: world.pos.x+=1; break;
            case 5: world.pos.y=origin.y+range+1; break;
            case 6: world.los=false; break;
            case 7: world.castStatus=1; break;
            case 8: world.secondary=true; break;
            case 9: world.otherPlayer=true; break;
            case 10: world.attached=true; break;
        }
        assert(!sample(125).valid());
        assert(!aim.center.valid());
        world={};
        world.ped=true;
        world.ray=false;
        assert(!sample(150).valid());
    }

    // A real hit, including an anchor, takes precedence over a cached one.
    world.ray=world.trailerExists=true;
    assert(sample(200).body.id==body);
    world.aimTrailer=true;
    assert(sample(220).body.id==trailer);
    world.wall=true;
    assert(sample(240).fixed);
    world.wall=world.ray=false;
    assert(!sample(260).valid());
    world={};
    assert(sample(280).body.kind==Kind::object);
    world.ray=false;
    assert(!sample(300).valid());

    // The host stub cannot aim different rays at different objects. Supply
    // a ray function that hits only the right edge of the sight.
    world={};
    world.car=true;
    world.pos.x+=1.3f;
    unsigned calls=0;
    const auto edge=[&](Ped ped,const View& sight) {
        ++calls;
        assert(ped==player && sight.valid());
        Hit hit{};
        hit.status=2;
        if (sight.aim.x>0) {
            hit.id=body;
            hit.point=sight.eye+sight.aim*24.f;
            hit.hit[0]=1;
        }
        return hit;
    };
    const auto side=aim.probe(player,view,400,edge);
    assert(calls==3 && side.body.id==body && side.onSurface);
    assert(!aim.center.valid()); // Right-clicking an edge miss cannot cut this car.
    world.ray=false;
    world.pos.x+=.05f;
    const auto follow=sample(450);
    assert(follow.body.id==body && std::abs(follow.point().x-side.point().x-.05f)<.001f);
    world.los=false;
    assert(!aim.probe(player,view,480,edge).valid());
    world.los=true;
    world.car=false;
    assert(!aim.probe(player,view,500,edge).valid()); // No soft lock on props.
    world.ped=true;
    world.pos.x=eye.x+.3f;
    world.pos.z-=.6f;
    assert(aim.probe(player,view,530,edge).body.id==body);
    assert(sample(580).body.id==body); // Shoulder height, not waist height.

    // Only a wall farther away than the body counts as a background miss.
    const auto distant=[](Ped,const View&) {
        Hit result{};
        result.status=2;
        result.hit[0]=1;
        result.point=eye+Vector3{0,32,0};
        return result;
    };
    assert(aim.probe(player,view,590,distant).body.id==body);
    assert(aim.center.fixed && view.depth(aim.center.point())==32.f);

    // A solid wall suppresses lateral casts and the remembered NPC.
    // Only the single upper probe is allowed against nearby scenery.
    world.wall=true;
    calls=0;
    const auto blocked=[&](Ped ped,const View& sight) {
        ++calls;
        return ray(ped,sight);
    };
    assert(aim.probe(player,view,610,blocked).fixed && calls==2);
    assert(aim.center.fixed && view.depth(aim.center.point())==8.f);

    // A cold edge miss with the street behind the target. The original
    // scenery hit remains selectable for a cut, even on a retained lock.
    world.wall=false;
    float depth=32.f;
    Entity obstacle{};
    const auto street=[&](Ped ped,const View& sight) {
        if (sight.aim.x!=0.f) return edge(ped,sight);
        ++calls;
        auto hit=distant(ped,sight);
        hit.id=obstacle;
        hit.point=sight.eye+sight.aim*depth;
        return hit;
    };
    for (bool car : {false,true}) {
        aim={};
        world.car=car;
        world.ped=!car;
        calls=0;
        assert(aim.probe(player,view,700,street).body.id==body && calls==3);
        assert(aim.center.fixed && view.depth(aim.center.point())==32.f);
        assert(aim.probe(player,view,720,street).body.id==body && calls==4);
        assert(aim.center.fixed && view.depth(aim.center.point())==32.f);
        world.los=false;
        assert(aim.probe(player,view,740,street).fixed);
        world.los=true;
    }

    // Neither a nearer wall nor a wall immediately behind the candidate
    // should lose to a side probe. A close hit only checks above.
    for (float distance : {18.f,24.4f,8.f}) {
        depth=distance;
        calls=0;
        assert(aim.probe(player,view,760,street).fixed && aim.center.fixed);
        assert(std::abs(view.depth(aim.center.point())-depth)<.0001f);
        if (distance==8.f) assert(calls==2);
    }
    depth=32.f;
    world.mission=true;
    assert(aim.probe(player,view,780,street).fixed); // Protected side target.
    obstacle=body;
    calls=0;
    assert(!aim.probe(player,view,800,street).valid() && calls==1);
    assert(!aim.center.valid()); // Protected centre target.
    world={};
    world.key=0x0029240B6BD0D6A0ull; // A recognised street fixture.
    calls=0;
    assert(aim.probe(player,view,820,street).fixed && calls==1 && aim.center.fixed);
    world={};
    world.car=world.aimed=true;
    world.ray=false;
    assert(sample(850).body.id==body && !aim.center.valid()); // Native aim assist.
    assert(!world.writes && !world.activations && !world.steps);

    // The top and bottom of the same narrow cone catch a roof or a
    // shoulder. Keep using the centre hit for cutting and depth tests.
    for (float sign : {-1.f,1.f}) {
        world={};
        world.ped=sign<0;
        world.car=!world.ped;
        aim={};
        calls=0;
        const auto vertical=[&](Ped ped,const View& sight) {
            ++calls;
            auto hit=distant(ped,sight);
            if (sign*sight.aim.z>0.f) {
                hit.id=body;
                hit.point=sight.eye+sight.aim*24.f;
            }
            return hit;
        };
        assert(aim.probe(player,view,900,vertical).body.id==body && calls<=5);
        assert(aim.center.fixed && std::abs(aim.depthLimit-32.15f)<.001f);
        assert(!aim.shifted(view));
        auto turned=view;
        turned.aim=View::direction({0,0,.01f});
        assert(aim.shifted(turned));
        world.mission=true;
        assert(aim.probe(player,view,940,vertical).fixed);
    }

    // Assist on known street poles preserves the exact height. The same
    // model must never provide an anchor while protected or attached.
    world={};
    aim={};
    world.key=0x0029240B6BD0D6A0ull;
    auto post=aim.probe(player,view,950,edge);
    assert(post.fixed && post.point().x>eye.x && post.point().z==eye.z);
    assert(!aim.center.valid() && !world.activations);
    world.attached=true;
    assert(!aim.probe(player,view,960,edge).valid());
    world.attached=false;
    world.mission=true;
    assert(!aim.probe(player,view,970,edge).valid());
    world.mission=false;
    world.los=false;
    assert(!aim.probe(player,view,980,edge).valid());
    world.staticPhysics=world.aimed=world.los=true;
    world.ray=false;
    assert(!sample(990).valid() && !world.activations); // Never wake a pole on a miss.

    // A seated person's torso is visible immediately in front of the
    // bench. Preserve the centre for cuts, including on a fresh click.
    for (float back : {7.f,15.f}) {
        aim={};
        world={};
        world.ped=world.scenario=true;
        world.pos=eye+Vector3{0,back-.16f,-.2f};
        float torso=back-.22f;
        const auto bench=[&](Ped,const View& sight) {
            Hit hit{};
            hit.status=2;
            hit.hit[0]=1;
            if (sight.aim.z>0.f) hit.id=body;
            hit.point=eye+sight.aim*(hit.id.valid() ? torso : back);
            return hit;
        };
        auto seated=[&]() { return aim.probe(player,view,995,bench,true); };
        assert(seated().body.id==body && aim.center.fixed);
        assert(std::abs(view.depth(aim.center.point())-back)<.001f);
        world.los=false;
        assert(seated().fixed);
        world.los=true;
        world.scenario=false;
        assert(seated().fixed);
        world.scenario=true;
        world.mission=true;
        assert(seated().fixed);
        world.mission=false;
        world.attached=true;
        assert(seated().fixed);
        world.attached=false;
        world.secondary=true;
        assert(seated().fixed);
        world.secondary=false;
        world.pos.y+=.4f;
        assert(seated().fixed); // Root behind an obstacle.
        world.pos.y-=.4f;
        torso=back+.1f;
        assert(seated().fixed); // Visible waist cannot override a nearer wall.
        torso=back-.22f;
        const auto person=seated();
        assert(person.body.id==body && !world.writes && !world.activations && !world.scenarioExits);
        auto wall=aim.center;
        wall.body.at.x+=3.f;
        mad::Network span;
        assert(span.connect(person,wall,996) && !world.scenarioExits);
        assert(!span.connect(person,wall,997) && !world.scenarioExits);
        world.attached=world.seatAttachment=true;
        melee::Frame seatedFrame{player,{},1200,1200,melee::Phase::holstered,0,0};
        for (int i=0;i<25;++i) {
            seatedFrame.now+=20;
            span.update(seatedFrame,false);
        }
        assert(span.links.size()==1 && !world.scenarioExits && !world.writes);
        span.nodes[1].end.body.at.x+=2.f;
        seatedFrame.now+=20;
        span.update(seatedFrame,false);
        assert(world.scenarioExits==1 && !world.writes && !world.knockouts);
        world.mission=true;
        seatedFrame.now+=20;
        span.update(seatedFrame,false);
        assert(span.links.empty());

        // A bench attachment stays intact until a deliberate pull. ZPEFM
        // owns the exit if it picks the person up before the winch does.
        world.mission=false;
        world.scenarioExits=0;
        const auto sitter=seated();
        assert(sitter.body.seat && span.connect(sitter,wall,seatedFrame.now));
        for (int i=0;i<200;++i) {
            seatedFrame.now+=20;
            span.update(seatedFrame,false);
        }
        assert(span.links.size()==1 && span.nodes[0].seated && !world.scenarioExits);
        span.nodes[1].end.body.at.x+=2.f;
        seatedFrame.held=body;
        seatedFrame.now+=20;
        span.update(seatedFrame,false);
        assert(!world.scenarioExits && !world.knockouts && !world.writes);
        seatedFrame.held={};
        seatedFrame.now+=20;
        span.update(seatedFrame,false);
        assert(world.scenarioExits==1 && !world.writes && !world.knockouts);
    }

    // Retry an incomplete ray once on a click. A second pending reply
    // cannot cut a visible strand or re-use the previous target.
    world={};
    world.car=true;
    calls=0;
    const auto busy=[&](Ped ped,const View& sight) {
        auto hit=ray(ped,sight);
        if (++calls!=2) hit.status=1;
        return hit;
    };
    assert(aim.probe(player,view,1000,busy,true).body.id==body && calls==2);
    assert(!aim.probe(player,view,1020,busy,true).valid() && calls==4);
    assert(!aim.center.valid() && !aim.clearMiss && aim.depthLimit==0.f);
    world.mission=true;
    assert(!sample(1040).valid() && std::abs(aim.depthLimit-24.15f)<.001f);

    // Near the range limit the car was rejected even though its bumper
    // was 41.12 m away. A stale hit far from the vehicle must still fail.
    world.mission=false;
    world.key=0xBF0A70C52349C98Full;
    world.pos=origin+Vector3{0,43.2f,0};
    float bumper=41.12f;
    const auto patrolRay=[&](Ped ped,const View& sight) {
        auto h=ray(ped,sight);
        h.point=origin+Vector3{0,bumper,0};
        return h;
    };
    const auto bumperHit=aim.probe(player,view,1040,patrolRay,true);
    assert(bumperHit.onSurface && bumperHit.body.id==body);
    bumper=42.01f;
    assert(!aim.probe(player,view,1040,patrolRay,true).valid());
    bumper=20.f;
    assert(!aim.probe(player,view,1040,patrolRay,true).valid());

    // Permission for a police vehicle requires an actual hit. A visible
    // edge can qualify. An aim assist handle or a cached hit cannot.
    for (auto key : {0x813B4B530E463889ull,0x0BB9FDEFC4BDE3DBull}) {
        world={};
        world.car=world.mission=true;
        world.key=key;
        auto patrol=aim.update(player,view,1041,true);
        assert(patrol.body.id==body && patrol.onSurface && patrol.body.patrol && aim.center.same(patrol));
        assert(!candidate(body,player,view).id.valid() && !aim.last.valid());
        world.ray=false;
        world.aimed=true;
        assert(!sample(1042).valid());
        auto wing=aim.probe(player,view,1043,edge,true);
        assert(wing.body.id==body && wing.onSurface && wing.body.patrol);
        assert(!aim.last.valid() && !aim.center.valid());
        world.los=false;
        assert(!aim.probe(player,view,1043,edge,true).valid());
        world.los=true;
        obstacle={};
        depth=24.4f;
        assert(aim.probe(player,view,1043,street,true).fixed);
        world.ray=true;
        world.attached=true;
        assert(!sample(1044).valid() && !patrol.sample(player,origin));
        world.attached=false;
        world.key++;
        assert(!patrol.sample(player,origin));
        world.key=key;
        world.pos.y=origin.y+range+1;
        assert(!sample(1045).valid());
    }
    world={};
    world.car=world.mission=true;
    world.key=0x72373068D9E0599Eull; // A shared sedan.
    assert(patrolOfficer(0xE0D227A44387B3E9ull) && !patrolOfficer(world.key));
    assert(policeResponse(world.key,false,0,true));
    assert(!policeResponse(world.key,false,0,false));
    assert(!policeResponse(0x785D0AEFE4DFABBBull,true,2,true));
    VEHICLE::siren=true;
    assert(!sample(1046).valid());
    PLAYER::wanted=2;
    auto patrol=sample(1047);
    assert(patrol.body.patrol && patrol.body.id==body);
    world.mission=false;
    auto incoming=sample(1047);
    world.mission=true;
    VEHICLE::siren=false;
    assert(incoming.body.patrol && incoming.sample(player,origin));
    assert(!sample(1048).valid() && patrol.sample(player,origin));
    VEHICLE::siren=true;
    for (auto key : {0x3B0670BEA7102573ull,0x785D0AEFE4DFABBBull,0x58FC7079F9A30ABAull,0x1234ull}) {
        world.key=key;
        assert(!sample(1049).valid()); // Ambulance, helicopter or unknown model.
    }
    VEHICLE::siren=false;
    PLAYER::wanted=0;
    world.key=0xBF0A70C52349C98Full;
    world.driverKey=0xEAF0F93068C22048ull; // Patrol driver from the two-star pursuit.
    assert(sample(1049).body.patrol);
    world.playerRide=body;
    assert(!sample(1049).valid() && !aim.probe(player,view,1049,edge,true).valid());
    world.playerRide={};
    world.driverKey=0;
    assert(!sample(1049).valid() && !aim.probe(player,view,1049,edge,true).valid());
    world.mission=false;
    assert(sample(1050).body.id==body);
    world.inCar=true;
    assert(playerVehicle(player,Vehicle{3,3}));

    // A window hit resolves the seated NPC to the current vehicle.
    // The local socket follows the car even if the occupant moves.
    world={};
    world.trailerExists=world.ped=world.rider=true;
    world.ride=trailer;
    world.trailerPosition=world.pos+Vector3{.5f,0,0};
    const auto window=[&]() { return aim.update(player,view,1051,true); };
    auto throughGlass=window();
    assert(throughGlass.body.id==trailer && aim.center.same(throughGlass) && throughGlass.onSurface);
    // The animation flag can say "on foot" during a seat transition.
    // Trust a verified current vehicle over that transient flag.
    world.rider=false;
    assert(window().body.id==trailer);
    world.rider=true;
    const auto socket=throughGlass.point();
    world.trailerPosition.y+=2;
    assert(throughGlass.sample(player,origin) && throughGlass.point().y==socket.y+2);
    world.otherPlayer=true;
    assert(!window().valid());
    world.otherPlayer=false;
    world.secondary=true;
    assert(!window().valid());
    world.secondary=false;
    world.entering=true;
    assert(!window().valid());
    world.entering=false;
    world.playerRide=trailer;
    assert(!window().valid());
    world.playerRide={};
    world.mission=true;
    assert(!window().valid());
    world.key=0x813B4B530E463889ull;
    assert(window().body.patrol);
    world.trailerExists=false;
    assert(!window().valid() && !world.writes && !world.activations);

    // A hit on an unlinked car blocks a cut behind it. When two strands
    // cross the dot, remove the visible one first even if it is older.
    world={};
    world.car=true;
    world.pos=eye+Vector3{0,6,0};
    assert(sample(1080).body.id==body);
    mad::Network cables;
    mad::End a{},b{};
    a.fixed=b.fixed=true;
    for (float depth : {12.f,20.f}) {
        a.body.at=eye+Vector3{-3,depth,0};
        b.body.at=eye+Vector3{3,depth,0};
        assert(cables.connect(a,b,1080));
    }
    for (auto& node : cables.nodes) node.live=true;
    for (auto& link : cables.links) {
        auto& span=link.spans[0];
        span.a={.46f,.5f};
        span.b={.54f,.5f};
        span.nearA=span.nearB=view.depth(cables.nodes[link.a].end.point());
    }
    assert(cables.underSight(aim.center,aim.depthLimit)==cables.links.size());
    assert(cables.underSight({},0.f)==cables.links.size());
    assert(cables.underSight({},30.f)==0);
    assert(cables.underSight(a,30.f)==1);

    // The nearest junction wins when two snap radii overlap.
    b.body.at.x=-3.f+eye.x+.45f;
    auto junction=b;
    junction.body.at.y+=4;
    assert(cables.connect(b,junction,1100));
    auto between=a;
    between.body.at.x+=.26f;
    assert(length(cables.snapAnchor(between).point()-b.point())<.001f);

    // An unfinished cut and a brief attachment state both preserve the
    // first pin. No physics may be applied during that grace period.
    const auto previousModule=mad::module;
    const auto previousHistory=cueHistory;
    const auto previousPlayed=mad::played;
    mad::module=&world;
    mad::Device local{};
    local.pin=sample(1140);
    melee::Frame frame{player,{},1160,1160,melee::Phase::equipped,1,0};
    world.cablesEnabled=true;
    world.castStatus=1;
    assert(local.tick(frame,false) && local.pin.body.id==body && local.rejected==frame.wall);
    world.castStatus=2;
    frame.grip=0;
    frame.attack=1;
    world.attached=world.wall=true;
    frame.now=frame.wall=1180;
    assert(local.tick(frame,false) && local.pending && local.pin.body.id==body);
    assert(local.net.links.empty() && !world.activations && !world.writes);
    world.attached=false;
    frame.attack=0;
    frame.now=frame.wall=1200;
    assert(local.tick(frame,false) && !local.pending && local.pin.body.id==body);
    frame.attack=1;
    frame.now=frame.wall=1220;
    assert(local.tick(frame,false) && local.net.links.size()==1 && local.pin.fixed);
    mad::module=previousModule;
    mad::played=previousPlayed;
    cueHistory=previousHistory;
    drawing::reset();
    world={};
}
