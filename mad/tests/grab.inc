// Use the registered input handler and the production frame order. A half
// metre of stretch at 50 Hz can already cause a fall on a free endpoint.
{
    enum class GripCase { person, prop, carton, resume, rider, timeout };
    static GripCase test;
    waitHandler=[](DWORD delay) {
        assert(!delay && world.ms<4000);
        world.ms+=20;
        drawing::reset();
        // The native knuckles are already drawn.
        if (world.ms<2200) return;
        const unsigned frame=(world.ms-2200)/20;
        auto& net=device.net;
        const bool opposite=world.aimTrailer;
        if (frame==0) {
            const mad::End first{{body,model(body),world.ped ? Kind::person : Kind::object,world.pos}};
            mad::End other{};
            if (opposite) other.body={trailer,model(trailer),Kind::vehicle,world.trailerPosition};
            else {
                other.fixed=true;
                other.body.at=world.trailerPosition;
            }
            assert(net.connect(first,other,world.ms));
            return;
        }
        if (frame==1) {
            assert(net.links.size()==1 && !world.knockouts && !world.writes);
            if (!opposite) world.pos.y+=.5f;
            press(VK_RBUTTON);
            return;
        }
        assert(held.id==(opposite ? trailer : body) && !world.knockouts);
        if (!opposite) {
            assert(net.links.size()==1 && net.nodes[0].end.body.id==body);
            if (world.ped) {
                // Only ZPEFM's initial stop may precede the guided step.
                assert(world.writes<=1 && length(world.velocity)==0 && world.steps>0);
            } else if (world.fragile) {
                assert(!world.writes && world.steps==frame-1 && world.suspended);
            } else {
                assert(world.writes==frame-1 && world.velocity.y<0);
                assert(length(world.velocity)<4.f);
            }
            if (frame==3) throw Done{};
            return;
        }

        // The player carries the vehicle while the pedestrian at the other
        // end briefly starts to enter it. Keep the line but do not pull them.
        assert(!world.writes && !world.steps && !world.suspended);
        if (frame==2) {
            assert(net.links.size()==1 && world.trailerWrites==1);
            world.entering=true;
            world.pos.y+=.5f;
        }
        if (frame==3 || frame==4) {
            assert(net.links.size()==1 && net.nodes[0].waiting && !net.nodes[0].ready);
            if (frame==4 && test!=GripCase::timeout) {
                world.entering=false;
                world.rider=test==GripCase::rider;
                world.pos.y-=.5f;
            }
        }
        if (test==GripCase::resume && frame==7) {
            assert(net.links.size()==1 && net.nodes.size()==2);
            const auto& person=net.nodes[0];
            assert(person.live && !person.waiting && person.ready);
            assert(person.end.body.id==body && person.end.body.key==model(body));
            throw Done{};
        }
        if ((test==GripCase::rider && frame==5) ||
            (test==GripCase::timeout && frame==5+Pickup::grace/20)) {
            assert(net.links.empty() && net.nodes.empty());
            throw Done{};
        }
    };
    for (auto item : {GripCase::person,GripCase::prop,GripCase::carton,GripCase::resume,GripCase::rider,GripCase::timeout}) {
        test=item;
        world={};
        world.cablesEnabled=true;
        world.fragile=item==GripCase::carton;
        if (world.fragile) world.key=0xF9E65DECA688C78Cull;
        world.ped=item!=GripCase::prop && !world.fragile;
        world.trailerExists=world.aimTrailer=world.ped && item!=GripCase::person;
        press(VK_RBUTTON,false);
        press(VK_LBUTTON,false);
        try { run(); } catch (const Done&) {}
        press(VK_RBUTTON,false);
        reloadHandler();
        assert(!world.suspended && !held.id.valid() && device.net.links.empty());
    }
    world={};
    Target debris{body,model(body),Kind::object,world.pos};
    world.broken=true;
    assert(!debris.valid(player));
    world={};
    std::puts("Taut first grabs and opposite-end entry, recovery, rider and timeout passed");
}
