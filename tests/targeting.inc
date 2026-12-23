// A probe can leave populated outputs even if its status is not complete.
{
    world={};
    const auto view=camera(player);
    auto aim=[&] { return acquire(player,view,ray(player,view)); };
    for (unsigned status : {0u,1u}) {
        world.castStatus=status;
        world.ray=true;
        world.aimed=false;
        assert(!aim().id.valid());
        world.ray=false;
        world.aimed=true;
        assert(!aim().id.valid());
    }
    world.castStatus=2;
    assert(aim().id==body);

    BlockedProp blocked;
    const Target prop=aim();
    Target neighbor=prop;
    ++neighbor.id.b;
    blocked.remember(prop,100);
    assert(!blocked.filter(aim(),101).id.valid());
    assert(blocked.filter(neighbor,102).id==neighbor.id);
    blocked.remember(neighbor,700);
    assert(!blocked.filter(prop,2099).id.valid());
    assert(blocked.filter(prop,2100).id==body);
    assert(!blocked.filter(neighbor,2100).id.valid());

    blocked.remember(prop,2200);
    world.pos.x+=.1f;
    assert(!blocked.filter(aim(),2220).id.valid());
    world.pos.x+=.1f;
    assert(blocked.filter(aim(),2240).id==body);
    world.pos=prop.at;
    assert(blocked.filter(aim(),2260).id==body);
    blocked.remember(prop,2300);
    world.key^=1ull<<48;
    assert(blocked.filter(aim(),2320).id==body);
    for (Kind kind : {Kind::vehicle,Kind::person,Kind::animal}) {
        Target moving=prop;
        moving.kind=kind;
        blocked.remember(moving,2500);
        assert(blocked.filter(moving,2520).id==body);
        assert(blocked.filter(prop,2540).id==body);
    }
    blocked.remember(prop,UINT_MAX-100u);
    assert(!blocked.filter(prop,100).id.valid());
    assert(blocked.filter(prop,1900).id==body);
}

// Verify the actual probe endpoints. The simulated hit alone does not
// prove the ray reached the target. MAD keeps the short default range.
{
    world={};
    const auto view=camera(player);
    world.pos=origin+Vector3{0,180.f,0};
    const auto shortHit=ray(player,view);
    assert(world.probeEnd.y==origin.y+42.f && !acquire(player,view,shortHit).id.valid());
    const auto direct=gravityRay(player,view);
    assert(world.probeEnd.y==origin.y+180.f && gravityTarget(player,view,direct,true).id==body);
    world.pos.y+=.01f;
    assert(!gravityTarget(player,view,gravityRay(player,view),true).id.valid());

    world.ray=false;
    const auto miss=gravityRay(player,view);
    world.ray=world.car=true;
    world.key=0x27169B29EB40B641ull; // Cargobob
    world.pos=eye+Vector3{-1.8f,150.f,0};
    assert(gravityTarget(player,view,miss,true).id==body);
    assert(world.probeEnd.x<eye.x && std::abs(length(world.probeEnd-origin)-180.f)<.02f);
    world.los=false;
    assert(!gravityTarget(player,view,miss,true).id.valid());
    world.pos.x=eye.x;
    world.los=world.wall=world.aimed=true;
    assert(!gravityTarget(player,view,gravityRay(player,view),true).id.valid());

    // At full reach a rotor can be in range with the hub over 12 m farther away.
    world.wall=world.aimed=false;
    world.pos=origin+Vector3{0,gravityRange+16.f,0};
    auto rotor=gravityRay(player,view);
    rotor.point=origin+Vector3{0,gravityRange,0};
    auto heavy=gravityTarget(player,view,rotor,true);
    Pickup grip{};
    assert(heavy.id==body && grip.refresh(heavy,player,view,100,true));
    world.key=0xBF0A70C52349C98Full; // No extra tolerance for cars.
    assert(!gravityTarget(player,view,rotor,true).id.valid());
}

// The dot can fall on a hedge or a garage wall just past a visible panel.
// The stub's second entity supplies the separate hit at the right edge.
{
    world={};
    const auto view=camera(player);
    world.staticProp=world.staticPhysics=true;
    Hit backdrop=gravityRay(player,view);
    const float depth=view.depth(backdrop.point);
    float edgeDepth=depth-1.6f;
    const auto edge=[&](Ped ped,const View& sight) {
        assert(ped==player && sight.valid());
        Hit h{};
        h.status=2;
        if (sight.aim.x>0) {
            h.hit[0]=1;
            h.id=trailer;
            h.point=sight.eye+sight.aim*edgeDepth;
        }
        return h;
    };
    const auto aim=[&](bool click=false) { return gravityTarget(player,view,backdrop,click,edge); };
    for (auto key : {0x7BCA4C8F369D4D16ull,0xE9ACBD08A9AA8D46ull}) {
        world.key=key;
        assert(acquire(player,view,backdrop).id==body); // Shared MAD path.
        assert(!aim().id.valid() && !aim(true).id.valid());
        world.aimed=true;
        Hit miss{};
        miss.status=2;
        assert(!gravityTarget(player,view,miss,true,edge).id.valid());
        world.aimed=false;
    }
    world.trailerExists=true;
    world.trailerPosition=backdrop.point+Vector3{1.f,-.35f,0};
    assert(aim().id==trailer && aim(true).id==trailer);
    world.key=0x8D2CA5838F10D697ull; // A palm has no recorded stall.
    assert(aim().id==body);
    world.staticPhysics=false;
    assert(aim().id==trailer);
    world.key=0x7BCA4C8F369D4D16ull;
    world.staticPhysics=true;
    world.trailerIsPerson=true;
    assert(!aim().id.valid()); // Only an actual panel gets reduced centre clearance.
    world.trailerPosition.y-=1.f;
    assert(aim().id==trailer);
    world.trailerIsPerson=false;
    world.trailerPosition.y+=1.f;
    backdrop.id={}; // The same vehicle in front of a bare wall.
    assert(aim().id==trailer);
    for (auto flag : {&world.mission,&world.attached}) {
        *flag=true;
        assert(!aim().id.valid());
        *flag=false;
    }
    world.los=false;
    assert(!aim().id.valid());
    world.los=true;
    world.playerRide=trailer;
    assert(!aim().id.valid());
    world.playerRide={};
    world.secondary=world.ped=true;
    world.ride=trailer;
    assert(!aim().id.valid()); // The other playable character is using it.
    world.ride={};
    assert(aim().id==trailer);
    world.trailerPosition.y=backdrop.point.y+.1f;
    assert(!aim().id.valid());
    world.trailerPosition.y-=1.f;
    edgeDepth=depth-.1f;
    assert(!aim().id.valid());
    edgeDepth=depth+1.f;
    assert(!aim().id.valid());
    world.secondary=world.ped=world.trailerExists=false;
    world.car=world.aimed=true;
    world.pos.y=backdrop.point.y+.1f;
    assert(!aim().id.valid()); // A stale native aim lock just behind the wall.
    world.pos.y-=1.f;
    assert(aim().id==body);
    assert(!world.writes && !world.trailerWrites && !world.activations);
}

// Exercise the script, including refresh and the delayed ragdoll impulse,
// while the held entity is still well beyond the old reach.
play([](unsigned frame) {
    if (!frame) {
        world.pos=eye+Vector3{0,155.f,0};
        key(VK_RBUTTON);
    }
    if (frame==3) {
        assert(locked() && held.id==body && world.velocity.y<0);
        key(VK_RBUTTON,false);
    }
    if (frame==4) {
        assert(!held.id.valid() && length(world.velocity)==0 && world.cue=="DROP");
        throw Done{};
    }
});
play([](unsigned frame) {
    if (!frame) {
        world.ped=true;
        world.pos=eye+Vector3{0,140.f,0};
        key(VK_RBUTTON);
    }
    if (frame==4) {
        assert(locked() && world.suspended && world.steps && world.pos.y<eye.y+140.f);
        key(VK_LBUTTON);
    }
    if (frame==5) key(VK_LBUTTON,false);
    if (frame==6) world.ragdoll=true;
    if (frame==7) {
        assert(!world.suspended && world.knockouts==1 && world.velocity.y==blastSpeed);
        throw Done{};
    }
});

// A mission helicopter needs a confirmed dispatch response and a physical
// hit. Neither aim assistance nor a player's own helicopter qualifies.
{
    world={};
    world.car=world.mission=true;
    world.pos=eye+Vector3{0,130.f,0};
    world.key=0x58FC7079F9A30ABAull; // PolMav
    const auto view=camera(player);
    auto aim=[&] { return gravityTarget(player,view,gravityRay(player,view),true); };
    assert(!aim().id.valid());
    PLAYER::wanted=2;
    VEHICLE::siren=true;
    assert(aim().patrol);
    world.ray=false;
    world.aimed=true;
    assert(!aim().id.valid());
    world.ray=true;
    world.playerRide=body;
    assert(!aim().id.valid());
    world.playerRide={};
    world.key=0x27169B29EB40B641ull;
    assert(!aim().id.valid());
    VEHICLE::siren=false;
    PLAYER::wanted=0;
}

// Integrate velocity long enough for an incorrect stall anchor to drop a
// stationary aircraft, then launch it along the elevated sight line.
for (const bool police : {true,false}) {
    static bool patrol;
    patrol=police;
    play([](unsigned frame) {
        if (!frame) {
            world.car=true;
            world.angles.x=.65f;
            world.pos=eye+camera(player).aim*160.f;
            world.key=patrol ? 0x58FC7079F9A30ABAull : 0x27169B29EB40B641ull;
            if (patrol) {
                world.mission=true;
                world.allowedPatrol=body;
                world.driverKey=0xEAF0F93068C22048ull;
            }
            key(VK_RBUTTON);
            return;
        }
        const auto view=camera(player);
        if (frame==1) {
            assert(held.id==body && held.patrol==patrol && world.velocity.z<0);
            assert(length(world.probeEnd-eye)>160.f);
        }
        if (frame<=250) world.pos=world.pos+world.velocity*MISC::GET_FRAME_TIME();
        if (frame==250) {
            assert(locked() && length(world.pos-view.anchor(true,patrol ? 14.f : 20.f))<.1f);
            key(VK_LBUTTON);
        }
        if (frame==251) key(VK_LBUTTON,false);
        if (frame==252) {
            assert(!held.id.valid() && length(world.velocity-view.aim*vehicleBlastSpeed)<.01f);
            throw Done{};
        }
    });
}

// A direct shot can select a recognised patrol car, even when dispatch
// marks it as mission-owned. Aim assist alone cannot opt in the car.
{
    world={};
    world.car=world.mission=true;
    world.key=0xBF0A70C52349C98Full; // Stanier G2
    const auto view=camera(player);
    auto aim=[&] { return gravityTarget(player,view,gravityRay(player,view),true); };
    assert(!aim().id.valid());
    world.driverKey=0xEAF0F93068C22048ull;
    auto car=aim();
    assert(car.id==body && car.patrol && !candidate(body,player,view).id.valid());
    world.ray=false;
    world.aimed=true;
    assert(!aim().id.valid());
    world.ray=true;
    world.driverKey=0;
    assert(!aim().id.valid() && car.sample(player,view));
    world.playerRide=body;
    assert(!car.valid(player));
    VEHICLE::siren=true;
    PLAYER::wanted=2;
    assert(!aim().id.valid());
    world.playerRide={};
    assert(aim().patrol);
    world.attached=true;
    assert(!aim().id.valid() && !car.valid(player));
    world.attached=false;
    world.key^=1ull<<48;
    assert(!aim().id.valid() && !car.valid(player));
    VEHICLE::siren=false;
    PLAYER::wanted=0;
    world.key=0x0BB9FDEFC4BDE3DBull; // Riot
    world.pos=origin+Vector3{0,gravityRange+1.2f,0};
    auto bumper=gravityRay(player,view);
    bumper.point=origin+Vector3{0,gravityRange,0};
    auto selectedCar=gravityTarget(player,view,bumper,true);
    assert(selectedCar.id==body && selectedCar.sample(player,view,gravityRange));
    for (float distance : {gravityRange+.01f,gravityRange-15.f}) {
        bumper.point=origin+Vector3{0,distance,0};
        assert(!gravityTarget(player,view,bumper,true).id.valid());
    }
}

// Hitting an occupant through a window targets their current car. The
// on-foot flag can lag by a frame. Never apply impulses to the occupant.
play([](unsigned frame) {
    if (!frame) {
        world.trailerExists=world.ped=world.mission=true;
        world.key=0xBF0A70C52349C98Full;
        world.driverKey=0xEAF0F93068C22048ull;
        world.ride=world.allowedPatrol=trailer;
        world.trailerPosition=world.pos+Vector3{.5f,0,0};
        key(VK_RBUTTON);
    }
    if (frame==1) {
        assert(held.id==trailer && locked() && world.trailerVelocity.y<0);
        world.ride={};
        world.driverKey=0;
        key(VK_LBUTTON);
    }
    if (frame==2) key(VK_LBUTTON,false);
    if (frame==3) {
        assert(world.trailerVelocity.y==vehicleBlastSpeed && !world.writes && !world.knockouts);
        throw Done{};
    }
});
{
    world={};
    world.trailerExists=world.ped=true;
    world.ride=trailer;
    world.trailerPosition=world.pos;
    const auto view=camera(player);
    auto aim=[&] { return gravityTarget(player,view,gravityRay(player,view),true); };
    assert(aim().id==trailer);
    for (auto flag : {&world.otherPlayer,&world.secondary,&world.entering,&world.attached,&world.mission}) {
        *flag=true;
        assert(!aim().id.valid());
        *flag=false;
    }
    world.pos=eye+Vector3{0,115.f,0};
    world.trailerPosition=world.pos+Vector3{0,13.f,0};
    assert(!aim().id.valid()); // Stale hit after the vehicle moved on.
    world.trailerPosition=world.pos;
    assert(aim().id==trailer);
    // Both the preview and the grip must pick up the helicopter, not its pilot.
    world.key=policeMaverick;
    world.mission=true;
    world.driverKey=0x43AAF17438E2447Full;
    assert(gravityTarget(player,view,gravityRay(player,view),false).id==trailer);
    assert(aim().id==trailer && aim().patrol);
    world.ray=false;
    const auto miss=gravityRay(player,view);
    world.ray=true;
    world.pos.x=eye.x-1.38f;
    assert(gravityTarget(player,view,miss,true).id==trailer);
    world.trailerPosition=world.pos+Vector3{0,13.f,0};
    assert(!aim().id.valid());
    world.trailerPosition=world.pos;
    world.trailerExists=false;
    assert(!aim().id.valid());
}

// The game can keep a bench sitter attached to the seat for several
// frames. Keep the shot, but wait until the game frees the person.
for (const bool direct : {true,false}) {
    static bool push;
    push=direct;
    play([](unsigned frame) {
        if (!frame) {
            world.ped=world.scenario=world.attached=world.seatAttachment=true;
            key(push ? VK_LBUTTON : VK_RBUTTON);
        }
        if (frame==1) key(VK_LBUTTON,false);
        if (frame==4) {
            assert(world.scenarioExits==1 && !world.writes && !world.knockouts && !world.suspended);
            world.attached=world.scenario=false;
        }
        if (frame==11) {
            if (push) assert(world.knockouts==1 && !world.suspended);
            else assert(held.id==body && world.suspended && world.steps && world.pos.z>5.f);
            reloadHandler();
            assert(!world.suspended);
            throw Done{};
        }
    });
}

// Just above a seat, accept an ambient person in front of the seat back.
// Merely looking must not interrupt the scenario or grant a protected hit.
{
    world={};
    world.ped=world.scenario=true;
    const auto view=camera(player);
    world.pos=eye+Vector3{0,7.f,0};
    Hit bench{};
    bench.status=2;
    bench.hit[0]=1;
    bench.point=eye+Vector3{0,7.2f,0};
    auto upper=[](Ped ped,const View& sight) {
        assert(sight.aim.z>0.f && sight.aim.x==0.f);
        auto h=ray(ped,sight);
        h.point=sight.eye+sight.aim*7.f;
        return h;
    };
    auto aim=[&] { return gravityTarget(player,view,bench,false,upper); };
    assert(aim().id==body && !world.scenarioExits && !world.activations);
    world.scenario=false;
    assert(!aim().id.valid());
    world.scenario=true;
    world.los=false;
    assert(!aim().id.valid());
    world.los=true;
    world.mission=true;
    assert(!aim().id.valid());
    world.mission=false;
    world.pos.y=bench.point.y+.1f;
    assert(!aim().id.valid());
    world.pos.y=eye.y+6.9f;
    bench.point.y=eye.y+7.03f;
    assert(!aim().id.valid() && !world.scenarioExits);
}
play([](unsigned frame) {
    if (!frame) world.ped=world.scenario=true;
    if (frame==8) {
        assert(world.cyan && !world.scenarioExits);
        key(VK_RBUTTON);
    }
    if (frame==10) {
        assert(locked() && world.steps && world.scenarioExits==1);
        key(VK_LBUTTON);
    }
    if (frame==11) key(VK_LBUTTON,false);
    if (frame==12) world.ragdoll=true;
    if (frame==15) {
        assert(world.velocity.y==blastSpeed && world.scenarioExits==1 && !world.suspended);
        throw Done{};
    }
});

// A physical prop that resists a pull must not immediately relock through
// either the sight or aim assist. A click on it must not play the launch cue.
play([](unsigned frame) {
    if (!frame) {
        world.staticProp=world.staticPhysics=true;
        key(VK_RBUTTON);
    }
    if (frame==1) assert(locked());
    if (frame==35) {
        assert(world.activations==1 && world.cue=="DROP");
        key(VK_RBUTTON,false);
    }
    if (frame==40) {
        assert(!world.cyan && !world.amber);
        key(VK_RBUTTON);
    }
    if (frame==42) key(VK_RBUTTON,false);
    if (frame==45) {
        world.ray=false;
        world.aimed=true;
        key(VK_LBUTTON);
    }
    if (frame==48) key(VK_LBUTTON,false);
    if (frame==55) {
        assert(world.activations==1 && cueHistory=="GRAB DROP");
        assert(!world.cyan && !world.amber);
        world.pos.x+=.3f;
        key(VK_RBUTTON);
    }
    if (frame==56) {
        assert(locked() && world.activations==2);
        throw Done{};
    }
});
