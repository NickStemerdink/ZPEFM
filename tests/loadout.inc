    // The overlay has its own script and draws before every yield, even
    // with no live player. Exercise it separately from the gameplay loop.
    assert((registeredScripts[0]==keepOverlay && registeredScripts[1]==run) ||
           (registeredScripts[1]==keepOverlay && registeredScripts[0]==run));
    world={};
    world.present=false;
    waitHandler=[](DWORD delay) {
        assert(!delay && world.bounds==3 && normalInput() && !world.tile && !world.title);
        world.bounds=0;
        if (++world.ms==3) throw Done{};
    };
    try { keepOverlay(); assert(false); } catch (const Done&) {}
    waitHandler=scriptWait;

    // Both respawn and release from custody can reuse the same player handle.
    play([](unsigned frame) {
        assert(world.bounds==3 && normalInput() && !world.writes);
        if (!frame) {
            key('A');
            world.dead=true;
            world.icon=world.owned=false;
            world.grantFrames=5;
        }
        if (frame==15) key('A',false);
        if (frame==60) { assert(!world.grants); world.dead=false; }
        if (frame==140) {
            assert(world.owned && world.grants==1 && world.restores==1 && world.selected==sim::pistol);
            world.cuffed=true;
            world.icon=world.owned=false;
            world.selected=sim::fists;
        }
        if (frame==200) { assert(world.grants==1); world.cuffed=false; }
        if (frame==280) {
            assert(world.owned && world.grants==2 && world.restores==2 && world.selected==sim::fists);
            throw Done{};
        }
    },sim::pistol);

    // A stolen item can still have a valid-looking equipped key for a while.
    play([](unsigned frame) {
        if (!frame) key(VK_RBUTTON);
        if (frame==1) {
            assert(locked());
            world.icon=world.owned=false;
        }
        if (frame>=2) assert(normalInput() && world.writes==2 && length(world.velocity)==0);
        if (frame==40) world.selected=sim::bat;
        if (frame==90) { assert(!world.grants); key(VK_RBUTTON,false); }
        if (frame==160) {
            assert(world.owned && world.grants==1 && world.restores==1 && world.selected==sim::bat);
            throw Done{};
        }
    });

    // Repeated refusal must leave the weapon alone between increasingly spaced attempts.
    play([](unsigned frame) {
        assert(normalInput() && !world.writes);
        if (!frame) { world.grantFails=true; key(VK_TAB,false); }
        if (frame==90) assert(world.grants==1);
        if (frame==140) assert(world.grants==2);
        if (frame==260) {
            assert(world.grants==2 && !world.restores && world.selected==sim::pistol);
            world.grantFails=false;
        }
        if (frame==360) {
            assert(world.grants==3 && world.owned && world.restores==1 && world.selected==sim::pistol);
            throw Done{};
        }
    },sim::pistol,false,true);

    // A new player must not inherit the previous character's retry delay.
    play([](unsigned frame) {
        assert(normalInput());
        if (!frame) { world.grantFails=true; key(VK_TAB,false); }
        if (frame==5) { assert(world.grants==1); world.present=false; }
        if (frame==15) {
            world.present=true;
            world.grantFails=false;
            world.selected=sim::fists;
        }
        if (frame==90) {
            assert(world.owned && world.grants==2 && world.restores==1 && world.selected==sim::fists);
            throw Done{};
        }
    },sim::pistol,false,true);

    // Confiscation cancels an outstanding delayed draw. A later manual pickup wins.
    play([](unsigned frame) {
        if (!frame) { world.delayDraw=true; key(VK_TAB,false); }
        if (frame==30) {
            assert(world.owned && !world.restores && world.selected==sim::pistol);
            world.owned=world.icon=false;
            key(VK_LBUTTON);
        }
        if (frame==75) {
            assert(normalInput() && world.grants==1);
            key(VK_LBUTTON,false);
            world.owned=world.icon=true;
            world.selected=sim::knuckles;
        }
        if (frame==90) {
            assert(!world.restores && world.reticle && !world.writes && world.selected==sim::knuckles);
            throw Done{};
        }
    },sim::pistol,false,true);

    // A long phone call must not cause the automatic draw to take over the mouse.
    play([](unsigned frame) {
        assert(normalInput() && !world.writes);
        if (!frame) { world.delayDraw=true; key(VK_TAB,false); }
        if (frame==240) world.selected=sim::knuckles;
        if (frame==245) {
            assert(world.grants==1 && world.restores==1 && world.selected==sim::fists);
            throw Done{};
        }
    },sim::fists,false,true);
