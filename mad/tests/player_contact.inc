void testPlayerContact() {
    using namespace zpefm;
    using namespace zpefm::mad;
    const Band bar{{-3,0,0},{3,0,0},0,true};
    const auto walk=[&](Vector3 from,Vector3 to,const Band& line) {
        return playerContact(from,to,line,line,.08f);
    };
    // Both samples miss the band. The leading surface still crosses it.
    const Vector3 south{0,-.55f,0},north{0,.55f,0};
    const auto hit=walk(south,north,bar);
    assert(hit.hit && hit.normal.y<-.999f && hit.normal.z==0);
    assert(hit.fraction>0 && hit.fraction<.5f && hit.u==.5f);
    assert(hit.penetration>0 && hit.penetration<=.46f && std::abs(hit.speed-13.75f)<.001f);
    assert(walk(north,south,bar).normal.y>.999f);
    assert(walk(south,north,Band{bar.b,bar.a,0,true}).normal.y<-.999f);
    assert(!walk({0,-.32f,0},{0,-.31f,0},bar).hit);
    assert(walk({0,-.28f,0},{0,-.27f,0},bar).hit);
    assert(!walk({0,-.2f,0},south,bar).hit);
    assert(!walk({0,-.2f,0},{.4f,-.2f,0},bar).hit);
    assert(!walk({3.4f,-.55f,0},{3.4f,.55f,0},bar).hit);
    assert(!walk({0,0,0},{0,0,0},bar).hit);

    // Shoulders and shins count, overhead and buried spans do not.
    for (float height : {-.85f,.79f,1.3f,-1.3f}) {
        Band line{{-3,0,height},{3,0,height},0,true};
        assert(walk(south,north,line).hit==(std::abs(height)<1.f));
    }
    Band slack{{-3,0,1.3f},{3,0,1.3f},0,false};
    slack.drop=.75f;
    assert(walk(south,north,slack).hit);
    assert(!walk({2.9f,-.55f,0},{2.9f,.55f,0},slack).hit);
    const Band steep{{0,0,-2},{.01f,0,2},0,true};
    const auto radial=walk(south,north,steep);
    assert(radial.hit && radial.normal.y<-.99f && radial.normal.z==0);

    Band moving=bar;
    moving.a.y=moving.b.y=-1.f;
    assert(playerContact(south,south,bar,moving,.08f).hit);
    assert(!playerContact(south,{0,-1.55f,0},bar,moving,.08f).hit);
    moving.a.y=0; // Sweep the loose end while keeping the pole fixed.
    assert(playerContact({2,-.55f,0},{2,-.55f,0},bar,moving,.08f).hit);
    assert(!playerContact({-2,-.55f,0},{-2,-.55f,0},bar,moving,.08f).hit);
    moving.b.y=-20;
    assert(!playerContact(south,south,bar,moving,.08f).hit);
    assert(!walk(south,{0,12,0},bar).hit);
    assert(!walk(south,{NAN,0,0},bar).hit);
    assert(!playerContact(south,north,bar,bar,.3f).hit);
    assert(!playerContact(south,north,bar,bar,0.f).hit);
}
