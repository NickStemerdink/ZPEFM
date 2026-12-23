// Exercise the complete production script without a game, GPU or save.
#include "plugin.cpp"

using namespace sim;
using namespace zpefm;

struct Done {};
void (*step)(unsigned);
void key(DWORD vk, bool down=true) {
    if (vk==VK_TAB || vk==VK_GAMEPAD_LEFT_SHOULDER) world.wheel=down;
    onKey(vk,1,0,FALSE,FALSE,!down,!down);
}
bool locked() { return world.reticle && world.amber && world.poses; }
bool normalInput() {
    return !world.mouseBlocked && !world.rightBlocked && !world.firingBlocked && !world.poses && !world.reticle;
}

void scriptWait(DWORD delay) {
    assert(!delay && world.ms<10000);
    world.ms+=20;
    // Inspect the last frame before sending the next frame's controls.
    if (world.reticle || world.tile || world.title) assert(world.bounds==3);
    if (world.ms>=2200) step((world.ms-2200)/20);
    world.bounds=0;
    hudBounds(); // The second ViceHook script also runs during inventory waits.
    world.hud.clear();
    world.reticle=world.cyan=world.amber=world.tile=world.title=false;
    world.modeBlocked=world.mouseBlocked=world.rightBlocked=world.firingBlocked=false;
    world.poses=0;
}

void play(void (*scenario)(unsigned), Hash weapon=sim::knuckles, bool owned=true, bool wheelOpen=false) {
    reloadHandler();
    cueHistory.clear();
    world={};
    world.selected=weapon;
    world.owned=world.icon=owned;
    key(VK_LBUTTON,false);
    key(VK_RBUTTON,false);
    key(VK_GAMEPAD_LEFT_SHOULDER,false);
    key(VK_TAB,wheelOpen);
    key(VK_F3,false);
    step=scenario;
    try { run(); } catch (const Done&) { return; }
    assert(false);
}

void wheelCycle(unsigned frame, DWORD wheelKey, DWORD itemsKey) {
    if (!frame) key(VK_RBUTTON);
    if (frame==1) { assert(world.writes==1); key(wheelKey); }
    if (frame==2) {
        assert(length(world.velocity)==0 && normalInput());
        key(VK_LBUTTON); // A click in the wheel must never become a shot.
    }
    if (frame==15) { assert(world.tile && world.title); key(itemsKey); }
    if (frame==17) {
        assert(!world.tile && !world.title && world.hud.empty());
        key(itemsKey,false);
        key(wheelKey,false);
    }
    if (frame==65) {
        assert(world.activations==1 && world.writes==2 && !world.amber && !world.poses);
        key(VK_LBUTTON,false);
        key(VK_RBUTTON,false);
    }
    if (frame==68) key(VK_RBUTTON);
    if (frame==69) { assert(world.activations==2 && locked()); throw Done{}; }
}

int main() {
    assert(DllMain(&world,DLL_PROCESS_ATTACH,nullptr));
    assert(reloadHandler);
    sound("GRAB");
    assert(world.cue=="GRAB");
    reloadHandler();
    assert(world.cue.empty());
    // At rest, reach out, pull toward the chest, push and release the arm.
    world={};
    Gesture hand;
    auto front=camera(player);
    hand.update(player,front,false,false,500,UINT_MAX);
    assert(!world.poses);
    hand.update(player,front,true,true,1000,UINT_MAX);
    const auto reach=world.hand-origin;
    hand.update(player,front,true,true,1600,UINT_MAX);
    const auto carry=world.hand-origin;
    hand.update(player,front,false,false,1620,0);
    const auto throwPose=world.hand-origin;
    assert(reach.y>carry.y+.15f && carry.z>.28f);
    assert(throwPose.y>reach.y+.05f && throwPose.z>carry.z);
    hand.update(player,front,false,false,2000,380);
    assert(world.poses==3);

    #include "pulse.inc"
    #include "loadout.inc"
    #include "targeting.inc"
    #include "feedback.inc"
    #include "throws.inc"

    // Adding the weapon must not change the player's selection or grab input.
    play([](unsigned frame) {
        assert(world.selected==sim::fists && normalInput() && !world.writes && world.hud.empty());
        if (!frame) { key(VK_LBUTTON); key(VK_RBUTTON); key('E'); key(VK_F3); }
        if (frame==45) {
            assert(world.owned && world.grants==1 && world.restores==1);
            throw Done{};
        }
    },sim::fists,false);
    play([](unsigned frame) {
        assert(normalInput() && !world.writes);
        if (!frame) {
            assert(!world.grants && !world.restores && !world.tile);
            key(VK_TAB,false); // Defer the grant while the player is choosing a weapon.
        }
        if (world.grants) world.selected=sim::bat; // A deliberate switch during the grace period wins.
        if (frame==90) {
            assert(world.grants==1 && !world.restores && world.selected==sim::bat);
            throw Done{};
        }
    },sim::fists,false,true);
    play([](unsigned frame) {
        if (!frame) {
            world.grantFails=true;
            world.icon=false;
            key(VK_TAB,false);
        }
        assert(world.selected==sim::pistol && normalInput() && !world.writes);
        if (frame==90) {
            assert(world.grants && !world.owned && !world.restores);
            throw Done{};
        }
    },sim::pistol,false,true);
    // A grant can finish while the phone still occupies the player's hand.
    play([](unsigned frame) {
        assert(normalInput() && !world.writes);
        if (!frame) { world.delayDraw=true; key(VK_TAB,false); }
        if (frame==100) {
            assert(world.owned && !world.restores && world.selected==sim::fists);
            world.selected=sim::knuckles;
        }
        if (frame==105) {
            assert(world.restores==1 && world.selected==sim::fists);
            throw Done{};
        }
    },sim::fists,false,true);
    play([](unsigned frame) {
        if (!frame) { world.delayDraw=true; key(VK_TAB,false); }
        if (frame==100) key(VK_TAB);
        if (frame==115) { key(VK_TAB,false); world.selected=sim::knuckles; }
        if (frame==120) {
            assert(!world.restores && world.reticle && world.selected==sim::knuckles);
            throw Done{};
        }
    },sim::fists,false,true);
    for (Hash weapon : {sim::fists,sim::pistol,sim::bat}) {
        play([](unsigned frame) {
            assert(normalInput() && !world.writes && world.hud.empty());
            assert(cueHistory.empty());
            assert(world.bounds==3);
            assert(!world.grants && !world.restores);
            if (!frame) { key(VK_RBUTTON); key('E'); key(VK_F3); }
            if (frame==4) key(VK_LBUTTON);
            if (frame==45) throw Done{};
        },weapon);
    }
    play([](unsigned frame) {
        assert(normalInput() && !world.writes);
        // Opening and closing Tab must not map or unmap the Wine surface.
        assert(world.bounds==3);
        if (!frame) { world.icon=false; key(VK_TAB); }
        if (frame==18) {
            assert(world.hud.empty() && !world.tile);
            world.icon=true;
        }
        if (frame==35) { assert(world.tile && world.title); key('Q'); }
        if (frame==38) { assert(world.hud.empty() && !world.tile && !world.title); key('Q',false); key('Q'); }
        if (frame==56) { assert(world.tile); key(VK_F3); }
        if (frame==58) { assert(world.tile); key(VK_TAB,false); }
        if (frame==60) throw Done{};
    },sim::pistol);
    play([](unsigned frame) {
        if (!frame) key(VK_RBUTTON);
        if (frame==1) { assert(locked()); key(VK_F3); }
        if (frame==2) {
            assert(locked()); // Function keys never change the selected weapon.
            world.selected=sim::fists;
        }
        if (frame==3) {
            assert(normalInput() && length(world.velocity)==0 && world.writes==3);
            key(VK_RBUTTON,false);
        }
        if (frame==4) { key(VK_RBUTTON); key('E'); key(VK_LBUTTON); }
        if (frame==6) {
            assert(normalInput() && world.writes==3);
            world.selected=sim::knuckles;
        }
        if (frame==25) {
            assert(world.writes==3 && !world.poses);
            key(VK_RBUTTON,false);
            key(VK_LBUTTON,false);
        }
        if (frame==30) key(VK_RBUTTON);
        if (frame==31) { assert(world.activations==2 && locked()); throw Done{}; }
    });
    play([](unsigned frame) {
        if (!frame) {
            // A failed native query may leave a plausible key in the output.
            world.weaponKnown=false;
            key(VK_LBUTTON);
        }
        if (frame==1) {
            assert(normalInput() && !world.writes);
            throw Done{};
        }
    });
    play([](unsigned frame) {
        if (!frame) {
            assert(world.reticle && world.cyan && !world.poses);
            key(VK_RBUTTON);
            return;
        }
        assert(world.mouseBlocked && world.rightBlocked && world.firingBlocked && world.activations==1);
        if (frame==1) assert(world.velocity.y<-25);
        if (frame<=130) assert(cueHistory=="GRAB");
        else if (frame<=210) assert(cueHistory=="GRAB CHARGE");
        else assert(cueHistory=="GRAB CHARGE LAUNCH");
        if (frame<=210) {
            assert(locked());
            // Integrate the commanded velocity and gravity for a free body.
            world.pos=world.pos+world.velocity*.02f;
            world.pos.z-=4.9f*.02f*.02f;
            if (frame==70 || frame==120)
                assert(length(world.pos-camera(player).anchor(false))<.03f);
            if (frame==70) world.angles={.25f,0,-.55f};
            if (frame==120) key(VK_LBUTTON);
            if (frame==170) world.angles={.22f,0,-.65f};
            if (frame==210) key(VK_LBUTTON,false); // 200 ms delay + 1600 ms of charging.
        } else {
            assert(world.writes==211 && length(world.velocity-camera(player).launch(1600))<.01f);
            assert(world.velocity.x>45 && world.velocity.z>20 && world.cue=="LAUNCH");
            if (frame==211) assert(world.amber && world.poses);
            if (frame==235) { assert(!world.poses && !world.amber); throw Done{}; }
        }
    });
    // After a full-power throw, a nearby car outside the ray must not
    // light up the idle sight or get grabbed on a fresh pull.
    play([](unsigned frame) {
        if (!frame) { world.car=true; key(VK_RBUTTON); }
        if (frame==1) { assert(locked()); key(VK_LBUTTON); }
        if (frame==2) key(VK_LBUTTON,false);
        if (frame==3) {
            assert(world.velocity.y==vehicleBlastSpeed && cueHistory=="GRAB LAUNCH");
            key(VK_RBUTTON,false);
            world.ray=false;
            world.pos.x+=1.1f;
        }
        if (frame>=20 && frame<=160) assert(world.reticle && !world.cyan && !world.amber);
        if (frame==160) key(VK_RBUTTON);
        if (frame==175) {
            assert(!world.amber && world.activations==1 && world.writes==3);
            throw Done{};
        }
    });
    // The game's own aim can still identify a car just off the centre ray.
    play([](unsigned frame) {
        if (!frame) {
            world.car=true;
            world.ray=false;
            world.aimed=true;
            world.pos.x+=1.1f;
            key(VK_RBUTTON);
        }
        if (frame==1) {
            assert(locked() && world.activations==1 && world.velocity.y<0);
            key(VK_RBUTTON,false);
        }
        if (frame==2) {
            assert(world.writes==2 && length(world.velocity)==0 && world.cue=="DROP");
            throw Done{};
        }
    });
    play([](unsigned frame) { wheelCycle(frame,VK_TAB,VK_XBUTTON2); });
    play([](unsigned frame) { wheelCycle(frame,VK_GAMEPAD_LEFT_SHOULDER,VK_GAMEPAD_RIGHT_SHOULDER); });
    play([](unsigned frame) {
        if (!frame) { key('W'); key(VK_RBUTTON); }
        if (frame==1) { assert(locked()); world.selected=sim::pistol; }
        if (frame==2) { assert(length(world.velocity)==0); key(VK_RBUTTON,false); }
        if (frame==4) { key(VK_RBUTTON); key(VK_LBUTTON); }
        if (frame==6) {
            assert(normalInput() && world.writes==2);
            world.selected=sim::knuckles;
        }
        if (frame==65) {
            assert(world.writes==2 && !world.amber && !world.poses);
            key(VK_RBUTTON,false);
            key(VK_LBUTTON,false);
        }
        if (frame==67) key(VK_RBUTTON);
        if (frame==68) { assert(locked() && world.activations==2); throw Done{}; }
    });
    // A stationary actor settles once and is always released on interruption.
    for (int reason=0;reason<5;++reason) {
        static int cause;
        cause=reason;
        play([](unsigned frame) {
            if (!frame) { world.pos.y=33.61f; world.ped=true; key(VK_RBUTTON); }
            if (frame==15) {
                assert(world.suspended && !world.steps && world.writes==1);
                if (cause==0) world.dead=true;
                if (cause==1) world.cuffed=true;
                if (cause==2) key(VK_TAB);
                if (cause==3) key(VK_RBUTTON,false);
                if (cause==4) {
                    reloadHandler();
                    assert(!world.suspended);
                    throw Done{};
                }
            }
            if (frame==17) { assert(!world.suspended); throw Done{}; }
        });
    }
    // A 220 ms hold gives a gentle toss with only 20 ms of charge.
    play([](unsigned frame) {
        static float releaseY;
        if (!frame) { world.ped=true; key(VK_RBUTTON); }
        if (frame==1) {
            assert(locked() && world.steps==1 && world.pos.y<50 && world.pos.y>49.8f && length(world.velocity)==0);
            key(VK_LBUTTON);
        }
        if (frame>=2 && frame<=11) assert(locked() && cueHistory=="GRAB");
        if (frame==12) {
            assert(locked() && cueHistory=="GRAB CHARGE");
            releaseY=world.pos.y;
            key(VK_LBUTTON,false);
        }
        if (frame==13) {
            assert(!world.suspended && world.velocity.y==launchSpeed(20) && world.amber && world.poses);
            assert(cueHistory=="GRAB CHARGE LAUNCH" && !world.knockouts);
        }
        if (frame==35) {
            assert(world.pos.y-releaseY>1.f && world.pos.y-releaseY<1.2f && !world.knockouts);
            throw Done{};
        }
    });
    play([](unsigned frame) {
        if (!frame) { world.ped=true; key(VK_RBUTTON); }
        if (frame==1) key(VK_LBUTTON);
        if (frame==91) {
            assert(!world.knockouts && world.suspended && world.steps>60 && length(world.velocity)==0);
            key(VK_LBUTTON,false);
        }
        if (frame==93) {
            assert(world.knockouts==1 && length(world.velocity)==0);
            world.ragdoll=true;
        }
        if (frame==98) {
            assert(world.knockouts==1 && world.writes==2 && !world.suspended && world.velocity.y==blastSpeed);
            throw Done{};
        }
    });
    play([](unsigned frame) {
        if (!frame) { world.ped=true; world.obstruction=true; key(VK_RBUTTON); }
        if (frame==40) {
            assert(!world.steps && !world.knockouts && world.cue=="DROP");
            throw Done{};
        }
    });
    play([](unsigned frame) {
        if (!frame) { world.ped=true; key(VK_RBUTTON); }
        if (frame==1) world.rider=true;
        if (frame==12) { assert(!world.suspended && world.writes==1 && !world.amber && !world.poses); throw Done{}; }
    });
    play([](unsigned frame) {
        if (!frame) { world.ped=world.animal=true; key(VK_RBUTTON); }
        if (frame==1) {
            assert(locked() && length(world.velocity)<9.2f);
            world.mission=true;
        }
        if (frame==12) { assert(!world.suspended && world.writes==1 && !world.amber && !world.poses); throw Done{}; }
    });
    play([](unsigned frame) {
        if (!frame) key(VK_RBUTTON);
        if (frame==1) world.inCar=true;
        if (frame==2) key(VK_RBUTTON,false);
        if (frame==5) {
            assert(normalInput() && length(world.velocity)==0 && !world.amber && !world.poses);
            throw Done{};
        }
    });
    play([](unsigned frame) {
        if (!frame) key(VK_RBUTTON);
        if (frame==1) world.focus=false;
        if (frame==2) {
            assert(world.hud.empty() && length(world.velocity)==0);
            world.focus=true;
        }
        if (frame==45) { assert(world.activations==1 && !world.amber && !world.poses); throw Done{}; }
    });
    play([](unsigned frame) {
        if (!frame) {
            assert(world.reticle && world.cyan);
            world.wall=true; // The crosshair moved since the last preview.
            key(VK_RBUTTON);
        }
        if (frame==1) {
            assert(!world.writes && !world.activations);
            key(VK_RBUTTON,false);
            world.wall=false;
            key(VK_LBUTTON); // A direct push also works without a preceding grab.
        }
        if (frame==20) {
            assert(!world.writes && !world.activations && cueHistory=="CHARGE");
            key(VK_LBUTTON,false);
        }
        if (frame==21) {
            assert(world.writes==1 && world.velocity.y==launchSpeed(180));
            assert(cueHistory=="CHARGE LAUNCH");
            throw Done{};
        }
    });
    // A quick click launches on release without playing the charge cue.
    play([](unsigned frame) {
        if (!frame) key(VK_LBUTTON);
        if (frame<=9) assert(!world.writes && !world.activations && cueHistory.empty());
        if (frame==9) key(VK_LBUTTON,false);
        if (frame==10) {
            assert(world.writes==1 && world.velocity.y==blastSpeed && cueHistory=="LAUNCH");
            throw Done{};
        }
    });
    // Both buttons pressed together still play the grab immediately.
    play([](unsigned frame) {
        if (!frame) { key(VK_RBUTTON); key(VK_LBUTTON); }
        if (frame>=1 && frame<=5) assert(locked() && cueHistory=="GRAB");
        if (frame==5) key(VK_LBUTTON,false);
        if (frame==6) {
            assert(world.velocity.y==blastSpeed && cueHistory=="GRAB LAUNCH");
            throw Done{};
        }
    });
    // Holding beyond full charge never restarts the cue. A miss and a reload
    // must each stop their own cue exactly once, even without a target.
    play([](unsigned frame) {
        assert(!world.writes && !world.activations);
        if (!frame) { world.wall=true; key(VK_LBUTTON); }
        if (frame<=10) assert(cueHistory.empty());
        if (frame>=11 && frame<=120) assert(cueHistory=="CHARGE");
        if (frame==120) key(VK_LBUTTON,false);
        if (frame>=121 && frame<=145) assert(world.cue.empty() && cueHistory=="CHARGE STOP");
        if (frame==135) key(VK_LBUTTON);
        if (frame==146) {
            assert(cueHistory=="CHARGE STOP CHARGE");
            reloadHandler();
            assert(world.cue.empty());
            reloadHandler();
            assert(cueHistory=="CHARGE STOP CHARGE STOP");
            throw Done{};
        }
    });
    play([](unsigned frame) {
        if (!frame) key(VK_RBUTTON);
        if (frame==1) world.key^=1ull<<48; // Same lower 32 bits, different model.
        if (frame==12) { assert(world.writes==1 && world.activations==1); throw Done{}; }
    });
    play([](unsigned frame) {
        if (!frame) key(VK_RBUTTON);
        if (frame==1) world.mission=true;
        if (frame==12) { assert(world.writes==1 && world.activations==1); throw Done{}; }
    });
    play([](unsigned frame) {
        if (!frame) key(VK_RBUTTON); // A body wedged in scenery never moves.
        if (frame==140) {
            assert(world.activations==1 && world.writes<60 && !world.amber && !world.cyan);
            world.trailerExists=world.aimTrailer=true;
        }
        if (frame==145) {
            assert(held.id==trailer && locked() && world.trailerWrites>0);
            key(VK_RBUTTON,false);
        }
        if (frame==146) {
            assert(!held.id.valid() && world.cue=="DROP");
            throw Done{};
        }
    });

    // A canceled charge must not push anything after control returns.
    for (int reason=0;reason<8;++reason) {
        static int cause;
        cause=reason;
        play([](unsigned frame) {
            if (!frame) key(VK_RBUTTON);
            if (frame==1) { assert(cueHistory=="GRAB"); key(VK_LBUTTON); }
            if (frame==12) {
                assert(cueHistory=="GRAB CHARGE");
                if (cause==0) key(VK_RBUTTON,false);
                if (cause==1) key(VK_TAB);
                if (cause==2) world.focus=false;
                if (cause==3) world.dead=true;
                if (cause==4) world.cuffed=true;
                if (cause==5) { key(VK_RBUTTON,false); key(VK_LBUTTON,false); }
                if (cause==6) key(VK_ESCAPE);
                if (cause==7) world.selected=sim::pistol;
            }
            if (frame>=13) {
                if (cause==0 || cause==5)
                    assert(cueHistory=="GRAB CHARGE DROP" || cueHistory=="GRAB CHARGE STOP DROP");
                else assert(cueHistory=="GRAB CHARGE STOP");
            }
            if (frame==14) {
                world.focus=true;
                world.cuffed=world.dead=false;
                world.selected=sim::knuckles;
                key(VK_TAB,false);
                key(VK_ESCAPE,false);
            }
            if (frame==40) key(VK_LBUTTON,false);
            if (frame==55) {
                assert(world.activations==1 && length(world.velocity)==0 && world.cue!="LAUNCH");
                throw Done{};
            }
        });
    }
    world={};
    auto pick=[] {
        auto view=camera(player);
        return acquire(player,view,ray(player,view)).id.valid();
    };
    world.ray=false;
    world.aimed=true;
    assert(pick());
    world.wall=true;
    assert(!pick());
    world.car=true;
    assert(!pick());
    world.wall=false;
    world.los=false;
    assert(!pick());
    world.los=true;
    assert(pick());
    world.aimed=false;
    assert(!pick());
    world={};
    world.attached=true;
    assert(!pick());
    world.attached=false;
    world.staticProp=true;
    assert(!pick());
    world.staticProp=false;
    world.pos.y=origin.y+range+1;
    assert(!pick());
    world={};
    assert(!candidate(player,player,camera(player)).id.valid());
    world.ped=true;
    assert(pick());
    world.secondary=true;
    assert(!pick());
    world.secondary=false;
    world.otherPlayer=true;
    assert(!pick());
    world.otherPlayer=false;
    world.mission=true;
    assert(!pick());
    world.mission=false;
    world.animal=true;
    assert(pick());
    std::puts("ZPEFM simulated script, targeting, input and HUD tests passed");
}
