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
