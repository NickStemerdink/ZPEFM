    // Holding right mouse over empty space or a wall must not claim a target.
    play([](unsigned frame) {
        assert(world.reticle);
        if (!frame) {
            world.ray=false;
            key(VK_RBUTTON);
        }
        if (frame==5) {
            world.wall=true;
            world.aimed=true;
        }
        if (frame>=1 && frame<=10)
            assert(!world.cyan && !world.amber && !world.activations);
        if (frame==10) {
            key(VK_RBUTTON,false);
            world.wall=world.aimed=false;
            world.ray=true;
        }
        if (frame==18) {
            assert(world.cyan && !world.amber);
            key(VK_RBUTTON);
        }
        if (frame==19) {
            assert(locked() && !world.cyan);
            key(VK_LBUTTON);
        }
        if (frame==20) key(VK_LBUTTON,false);
        if (frame==21) {
            assert(world.cue=="LAUNCH");
            key(VK_RBUTTON,false);
            world.ray=false;
        }
        // The amber launch flash lasts 250 ms, even after the target leaves.
        if (frame>=21 && frame<=33) assert(world.amber && !world.cyan);
        if (frame==34) {
            assert(!world.amber && !world.cyan && world.activations==1);
            throw Done{};
        }
    });
