void testDepthBatch() {
    using namespace zpefm;
    using namespace zpefm::mad;
    using namespace sim;
    using namespace mad_depth;
    const auto oldModule=mad::module;
    const auto oldPlayed=mad::played;
    const auto oldCues=cueHistory;
    mad::module=&world;
    world={};
    world.cablesEnabled=world.car=world.trailerExists=true;
    world.pos.x+=5;
    world.trailerPosition.x+=3;
    static std::vector<Piece> packets;
    static unsigned sends=0;
    testRenderer=[](const Piece* pieces,uint32_t count,uint32_t stride)->uint32_t{
        assert(stride==sizeof(Piece) && count<=capacity);
        if (pieces) {
            packets.assign(pieces,pieces+count);
            ++sends;
        }
        return 1;
    };
    Device tool{};
    melee::Frame f{player,{},500,500,melee::Phase::equipped,0,0};
    const auto tick=[&](bool click=false) {
        f.now+=20;
        f.wall+=20;
        f.attack=click;
        drawing::reset();
        tool.tick(f,false);
        assert(!drawing::cable());
    };
    tick(true);
    assert(tool.pin.valid() && !packets.empty() && sends==1);
    assert((packets.front().style & brassStart) && (packets.back().style & plainEnd));
    assert(std::abs(packets.back().radius-.0275f)<.00001f && packets.back().radius<bandRadius);
    float joint[3]{};
    batch.camera.transform(ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(player,42),joint);
    assert(!std::memcmp(packets.back().b,joint,sizeof(joint)));
    tick();
    world.aimTrailer=true;
    tick(true);
    assert(tool.net.links.size()==1 && (packets.back().style & brassEnd));
    assert(std::abs(packets.front().radius-.0425f)<.00001f);
    tick();
    world.wall=true;
    tick(true);
    assert(tool.net.links.size()==2 && packets.size()>=2);
    assert(packets.back().style & brassEnd);
    unsigned sockets=0;
    for (const auto& piece : packets) {
        assert(piece.radius>0.f && piece.brightness>0.f);
        if (!(piece.style & plainStart)) ++sockets;
        if (!(piece.style & plainEnd)) ++sockets;
    }
    assert(sockets==4);
    f.phase=melee::Phase::holstered;
    tick();
    assert(tool.net.links.size()==2 && !packets.empty());
    f.phase=melee::Phase::paused;
    tick();
    assert(packets.empty() && !batch.published);
    f.phase=melee::Phase::holstered;
    tick();
    assert(!packets.empty());
    f.phase=melee::Phase::reset;
    tick();
    assert(packets.empty() && !batch.published && tool.net.links.empty());

    CableBatch local{};
    const View view{origin,eye,{0,1,0}};
    assert(!local.begin(view,nullptr));
    local.finish(nullptr);
    assert(local.begin(view,testRenderer));
    Span curve{};
    curve.from=eye+Vector3{-2,8,0};
    curve.to=eye+Vector3{2,8,0};
    curve.drop=.5f;
    curve.radius=.08f;
    assert(local.add(curve,1.f,true,true,true) && local.count>1);
    assert(local.pieces[0].a[0]==-2.f && local.pieces[0].a[2]==8.f);
    const auto* up=local.pieces[0].worldUp;
    assert(up[0]==0.f && up[1]==1.f && up[2]==0.f);
    for (unsigned i=0;i<local.count;i++) {
        const auto& p=local.pieces[i];
        assert((p.style & mad_depth::selected) && p.brightness==48.f);
        if (i) {
            assert((p.style & plainStart) && !(p.style & brassStart));
            assert(!std::memcmp(p.a,local.pieces[i-1].b,sizeof(p.a)));
        }
        if (i+1<local.count) assert((p.style & plainEnd) && !(p.style & brassEnd));
    }
    assert(local.pieces[local.count/2].a[1]<-.47f);
    local.count=capacity-1;
    assert(!local.add(curve,1.f,false,false,false) && local.count==capacity-1);
    testRenderer=nullptr;
    mad::module=oldModule;
    mad::played=oldPlayed;
    cueHistory=oldCues;
    world={};
    drawing::reset();
}
