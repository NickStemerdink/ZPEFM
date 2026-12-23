    // Only the active weapon owns the mode key. Mouse3 must never be blocked.
    resetPulse();
    play([](unsigned f){
        if (!f) { assert(world.modeBlocked); key(VK_MBUTTON); }
        if (f==2) key(VK_MBUTTON,false);
        if (f==3) { assert(!wave.live && !queries[0]); key('1'); }
        if (f==4) {
            assert(world.cyan && cueHistory=="MODE_UP");
            onKey('1',1,0,FALSE,FALSE,TRUE,FALSE);
        }
        if (f==5) { assert(world.cyan && cueHistory=="MODE_UP"); key('1',false); key(VK_MBUTTON); }
        if (f==6) key(VK_MBUTTON,false);
        if (f==8) { assert(!wave.live && !world.writes); key('1'); key('1',false); }
        if (f==10) { assert(cueHistory=="MODE_UP MODE_DOWN"); key(VK_LBUTTON); }
        if (f==11) key(VK_LBUTTON,false);
        if (f==15) {
            assert(world.writes==1 && world.cue=="LAUNCH" && !wave.live && !queries[0]);
            throw Done{};
        }
    });
    play([](unsigned f){
        if (!f) { key('1'); key('1',false); }
        if (f==3) { assert(!world.modeBlocked && normalInput() && cueHistory.empty()); throw Done{}; }
    },sim::fists);
    // A sub-frame click is one full-power pulse. The camera may rotate after release.
    resetPulse();
    play([](unsigned frame) {
        if (!frame) {
            world.ray=false;
            world.trailerExists=true;
            world.trailerPosition={17,36,4};
            world.pos={23,50,5};
            key('1'); key('1',false); key(VK_LBUTTON);
            key(VK_LBUTTON,false);
        }
        if (frame==1) assert(world.cue=="PULSE" && world.poses && wave.power==1.f);
        if (frame==6) { assert(pulse::lastFrame.radius>0); world.angles.z=3.14f; }
        if (frame==9) assert(!world.writes && !world.trailerWrites);
        if (frame==12) assert(!world.writes && world.trailerWrites==1);
        if (frame==65) assert(wave.live && pulse::lastFrame.radius>80.f);
        if (frame==77) {
            assert(!wave.live && !pulse::lastFrame.radius);
            assert(world.writes==1 && world.trailerWrites==1);
            assert(world.velocity.y>0 && world.velocity.x>0 && world.trailerVelocity.x<0);
            assert(length(world.trailerVelocity)>vehicleBlastSpeed && world.trailerVelocity.z>0);
            assert(length(world.velocity)>blastSpeed && world.velocity.z>0);
            for (auto n:queries) assert(n==1);
            key(VK_LBUTTON); key(VK_LBUTTON,false);
        }
        if (frame==78) { assert(wave.live && queries[0]==2); throw Done{}; }
    });
    resetPulse();
    play([](unsigned f){
        if (!f) { world.wall=true; key('1'); key('1',false); key(VK_LBUTTON); }
        if (f==18) { assert(world.cue=="CHARGE"); key(VK_LBUTTON,false); }
        if (f==19) assert(wave.live && wave.power>.035f && wave.power<.06f);
        if (f==90) { assert(!world.writes); throw Done{}; }
    });
    resetPulse();
    play([](unsigned f){
        if (!f) { key('1'); key('1',false); key(VK_LBUTTON); }
        if (f==4) key(VK_TAB);
        if (f==6) key(VK_TAB,false);
        if (f==10) key(VK_LBUTTON,false);
        if (f==15) { assert(!wave.live && !queries[0]); throw Done{}; }
    });
    resetPulse();
    play([](unsigned f){
        if (!f) { key('1'); key('1',false); key(VK_LBUTTON); }
        if (f==3) key(VK_LBUTTON,false);
        if (f==12) { assert(wave.live && pulse::lastFrame.radius>0); world.dead=true; }
        if (f==15) {
            assert(!wave.live && !pulse::lastFrame.radius && !world.writes);
            throw Done{};
        }
    });
    {
        for (int scenario=0;scenario<12;++scenario) {
            resetPulse();
            world={};
            world.ray=false;
            world.pos={20,42,4};
            world.attached=scenario==0;
            world.mission=scenario==1;
            world.staticProp=scenario==2;
            if (scenario==3) world.pos={20,25,4};
            if (scenario==4) world.pos={32,34,4};
            if (scenario==5) world.pos=origin+Vector3{0,pulse::reach+.1f,.35f};
            unavailable=scenario==6;
            overflow=scenario==7;
            world.ped=scenario==8;
            world.rider=world.ped;
            if (scenario==10 || scenario==11) {
                world.ped=world.scenario=true;
                world.attached=world.seatAttachment=scenario==10;
            }
            Flights queue{};
            wave.start(camera(player),1,0);
            for (unsigned ms=0;ms<=1600;ms+=20) {
                if (ms==260 && scenario==9) ++world.key;
                wave.tick(player,camera(player),{},queue,ms);
            }
            assert(world.writes==unsigned(overflow) && !wave.live && !world.scenarioExits);
            for (auto n:queries) assert(n==1);
        }
        resetPulse();
        play([](unsigned f){
            if (!f) { world.ped=true; key('1'); key('1',false); key(VK_LBUTTON); }
            if (f==1) key(VK_LBUTTON,false);
            if (f==10) world.pos={21,39,4};
            if (f==15) { assert(world.knockouts==1 && !world.writes); world.ragdoll=true; }
            if (f==16) {
                assert(world.writes==1 && world.velocity.y>blastSpeed && world.velocity.z>0);
                throw Done{};
            }
        });
        // A distant actor still receives the queued impulse after ragdoll starts.
        resetPulse();
        play([](unsigned f){
            if (!f) {
                world.ped=true;
                world.pos=origin+Vector3{0,86.f,.35f};
                key('1'); key('1',false); key(VK_LBUTTON);
            }
            if (f==1) key(VK_LBUTTON,false);
            if (f==69) assert(!world.knockouts && !world.writes);
            if (f==70) { assert(world.knockouts==1 && !world.writes); world.ragdoll=true; }
            if (f==71) {
                assert(world.writes==1 && length(world.velocity)>184.f && world.velocity.z>0);
                throw Done{};
            }
        });
        // A full crowd at the front must not exhaust the rest of the wave.
        // The last tick crosses the entire fade interval at a low frame rate.
        for (int scenario=0;scenario<3;++scenario) {
            resetPulse();
            world={};
            world.ray=false;
            world.car=true;
            world.pos=origin+Vector3{0,pulse::reach,.35f};
            world.wall=scenario==1;
            Flights queue{};
            auto view=camera(player);
            wave.start(view,1,0);
            auto& front=wave.sectionAt(12.f);
            front.used=pulse::marksPerSection;
            front.contacts=pulse::hitsPerSection;
            for (unsigned i=0;i<front.used;++i) front.marks[i]={{i+100,i+100},1,.7f,0,false};
            wave.count=front.used;
            wave.hits=front.contacts;
            wave.remember(trailer,12.f,1.f);
            assert(front.used==pulse::marksPerSection && front.marks[0].id==trailer);
            const auto heldBody=scenario==2 ? body : Entity{};
            for (unsigned ms=0;ms<=1400;ms+=100) wave.tick(player,view,heldBody,queue,ms);
            assert(wave.live && wave.count==pulse::marksPerSection+1 && !world.writes);
            wave.tick(player,view,heldBody,queue,1550);
            assert(!wave.live && !pulse::lastFrame.radius && world.writes==unsigned(!scenario));
            if (!scenario) assert(std::abs(length(world.velocity)-vehicleBlastSpeed*1.30f*.95f)<.01f);
        }
    }
    resetPulse();
    // The shared wheel tile can delegate to MAD. A press begun while delegated
    // must not become a release shot when control returns to ZPEFM.
    melee::testPartner=[](const melee::Frame* f)->BOOL {
        return f->phase==melee::Phase::equipped;
    };
    play([](unsigned frame){
        if (!frame) {
            assert(normalInput() && !world.modeBlocked);
            key('1'); key('1',false);
            key(VK_LBUTTON);
        }
        if (frame==2) melee::testPartner=nullptr;
        if (frame==5) key(VK_LBUTTON,false);
        if (frame==11) {
            assert(!wave.live && !queries[0] && !world.writes && cueHistory.empty());
            key(VK_LBUTTON);
        }
        if (frame==12) key(VK_LBUTTON,false);
        if (frame==14) { assert(world.writes==1 && !wave.live); throw Done{}; }
    });
    // Grab and throw in wide mode without changing the remembered empty-hand shot.
    play([](unsigned frame){
        if (!frame) { key('1'); key('1',false); }
        if (frame==1) key(VK_RBUTTON);
        if (frame==2) { assert(held.id==body); key(VK_LBUTTON); }
        if (frame==3) key(VK_LBUTTON,false);
        if (frame==4) {
            assert(!held.id.valid() && !wave.live && world.cue=="LAUNCH");
            key(VK_RBUTTON,false);
        }
        if (frame==6) key(VK_LBUTTON);
        if (frame==7) key(VK_LBUTTON,false);
        if (frame==9) { assert(wave.live && world.cue=="PULSE"); throw Done{}; }
    });
    resetPulse();
    play([](unsigned frame){
        if (!frame) { key('1'); key('1',false); key(VK_LBUTTON); }
        if (frame==15) { assert(world.cue=="CHARGE"); key(VK_RBUTTON); }
        if (frame==17) { assert(held.id==body); key(VK_LBUTTON,false); }
        if (frame==19) {
            assert(held.id==body && !wave.live && !queries[0]);
            key(VK_RBUTTON,false);
        }
        if (frame==22) { assert(!held.id.valid() && !wave.live); throw Done{}; }
    });
    play([](unsigned frame){
        if (!frame) { key('1'); key('1',false); key(VK_LBUTTON); }
        if (frame==40) { key('1'); key('1',false); }
        if (frame==96) key(VK_LBUTTON,false);
        if (frame==98) { assert(wave.live && wave.power==1.f); world.focus=false; }
        if (frame==102) { assert(!wave.live); throw Done{}; }
    });
    resetPulse();
