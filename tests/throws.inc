    // Physics can start several frames after a hard shot. A miss or an
    // ordinary weapon switch must not cancel an already committed throw.
    enum class FollowUp { missPull, missShot, wheel, holster, recapture, replaced, dead };
    for (auto action : {FollowUp::missPull,FollowUp::missShot,FollowUp::wheel,
                       FollowUp::holster,FollowUp::recapture,FollowUp::replaced,FollowUp::dead}) {
        static FollowUp next;
        next=action;
        play([](unsigned frame) {
            if (!frame) { world.ped=true; key(VK_LBUTTON); }
            if (frame==4) key(VK_LBUTTON,false);
            if (frame==5) {
                assert(world.knockouts==1 && world.cue=="LAUNCH" && world.writes==0);
                world.ray=next==FollowUp::recapture;
                switch (next) {
                    case FollowUp::missPull:
                    case FollowUp::recapture: key(VK_RBUTTON); break;
                    case FollowUp::missShot: key(VK_LBUTTON); break;
                    case FollowUp::wheel: key(VK_TAB); break;
                    case FollowUp::holster: world.selected=sim::fists; break;
                    case FollowUp::replaced: world.key^=1ull<<48; break;
                    case FollowUp::dead: world.dead=true; break;
                }
            }
            if (frame==7 && next==FollowUp::missShot) key(VK_LBUTTON,false);
            if (frame==9 && next!=FollowUp::recapture) world.ragdoll=true;
            if (frame==24) {
                assert(world.knockouts==1);
                if (next==FollowUp::recapture) {
                    assert(world.activations==2 && world.suspended && length(world.velocity)==0);
                } else if (next==FollowUp::replaced || next==FollowUp::dead) {
                    assert(!world.writes);
                } else {
                    assert(world.activations==1 && world.writes==1 && world.velocity.y==blastSpeed);
                }
                throw Done{};
            }
        });
    }

    // A hot reload is a drop. Never stop a different entity that reused the ID.
    for (bool change : {false,true}) {
        static bool replaced;
        replaced=change;
        play([](unsigned frame) {
            if (!frame) { world.car=true; key(VK_RBUTTON); }
            if (frame==1) {
                assert(locked() && world.velocity.y<0 && world.writes==1);
                if (replaced) world.key^=1ull<<48;
                reloadHandler();
                assert(!held.id.valid() && world.cue.empty());
                if (replaced) assert(world.writes==1);
                else assert(world.writes==2 && length(world.velocity)==0);
                throw Done{};
            }
        });
    }
