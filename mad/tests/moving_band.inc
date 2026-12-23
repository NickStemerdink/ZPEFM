{
    // One socket is on a vehicle. Neither the passing car nor the walker
    // belongs to the network, so only a real crossing can affect them.
    const auto attachBand=[](mad::Network& net,unsigned now) {
        world.trailerExists=true;
        world.trailerPosition={28,50,5};
        mad::End anchor{},socket{};
        anchor.fixed=true;
        anchor.body.at={12,50,5};
        socket.body={trailer,model(trailer),Kind::vehicle,world.trailerPosition};
        assert(net.connect(anchor,socket,now));
    };
    const auto advance=[](mad::Network& net,melee::Frame& frame) {
        world.pos=world.pos+world.velocity*.02f;
        world.trailerPosition=world.trailerPosition+world.trailerVelocity*.02f;
        frame.now+=20;
        frame.wall+=20;
        net.update(frame,false);
        assert(net.links.size()==1);
    };
    enum class Crossing { hit, high, regrab };
    for (auto test : {Crossing::hit,Crossing::high,Crossing::regrab}) {
        world={};
        world.car=true;
        world.ray=false; // The released car crosses between samples.
        world.pos={20,43,test==Crossing::high ? 9.f : 5.f};
        world.velocity={0,150,0};
        mad::Network net{};
        melee::Frame frame{player,body,1000,1000,melee::Phase::equipped,0,0};
        attachBand(net,frame.now);
        net.update(frame,false);
        assert(!world.writes);
        frame.held={};
        advance(net,frame);
        assert(!world.writes);
        if (test==Crossing::regrab) frame.held=body;
        bool slowed=false;
        for (int i=0;i<20;++i) {
            advance(net,frame);
            slowed|=world.velocity.y<120.f;
        }
        if (test==Crossing::hit) assert(world.writes && slowed);
        else assert(!world.writes && world.velocity.y==150.f);
    }

    // A walker steps through the middle without a ZPEFM launch. Report
    // a ray hit only while their body actually overlaps the band.
    world={};
    world.ped=true;
    world.pos={20,49.70f,5};
    world.velocity={0,1.5f,0};
    mad::Network net{};
    melee::Frame frame{player,{},1000,1000,melee::Phase::holstered,0,0};
    attachBand(net,frame.now);
    for (int i=0;i<20;++i) {
        world.ray=std::abs(world.pos.y+world.velocity.y*.02f-50.f)<.16f;
        advance(net,frame);
    }
    assert(world.knockouts==1);
    world={};
}
{
    // A high-speed object that skims the round end can hit even when
    // the closest point on the infinite line lies beyond that endpoint.
    const mad::Band band({12,50,5},{28,50,5},0,true);
    mad::Flight path{};
    path.elapsed=40;
    path.sweeping=true;
    path.body.kind=Kind::object;
    path.from={11.79f,47,5};
    path.body.at={11.79f,53,5};
    Vector3 point{};
    float time=2;
    assert(path.sweep(band,{},{},point,time));
    assert(length(point-band.a)<.001f && std::abs(time-.5f)<.001f);
    path.from.x=path.body.at.x=11.2f;
    time=2;
    assert(!path.sweep(band,{},{},point,time));

    // Only the far end moved four metres. The same stationary object
    // near the fixed pole was never covered by the rotating band.
    path.sweeping=false;
    path.from=path.body.at={12.2f,49,5};
    assert(!path.sweep(band,{},{0,4,0},point,time));
    path.from=path.body.at={27.8f,47,5};
    assert(path.sweep(band,{},{0,4,0},point,time));
    assert(point.x>27.3f && time>0 && time<1);
}
