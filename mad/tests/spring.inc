{
    Spring cable{8.f};
    Vector3 delta{1,1,1};
    assert(cable.step({0,7,0},{0,100,0},.02f,delta) && length(delta)==0);
    assert(cable.step({0,9,0},{0,-50,0},.02f,delta) && length(delta)==0);
    assert(cable.step({0,9,0},{50,0,-10},.02f,delta));
    assert(delta.x==0 && delta.y>0 && delta.z==0);
    assert(!cable.step({0,51,0},{},.02f,delta) && length(delta)==0);
    assert(!cable.step({0,NAN,0},{},.02f,delta) && length(delta)==0);
    assert(!cable.step({0,9,0},{0,NAN,0},.02f,delta) && length(delta)==0);
    for (float dt : {0.f,-1.f,NAN,INFINITY}) {
        cable.reel(dt);
        assert(cable.rest==8.f);
        assert(cable.step({0,9,0},{},dt,delta) && length(delta)==0);
    }
    assert(cable.step({0,9,0},{0,500,0},1.f,delta));
    assert(length(delta)<=Spring::maxAcceleration*.08f);
    Spring shortCable{.8f};
    shortCable.reel(.02f);
    assert(shortCable.rest==.8f);

    for (int fps : {15,30,60,144}) {
        const float dt=1.f/fps;
        Spring winch{16.f};
        for (int i=0;i<fps;++i) winch.reel(dt);
        assert(std::abs(winch.rest-6.f)<.001f);
        for (int i=0;i<fps;++i) winch.reel(dt);
        assert(winch.rest==1.25f);

        // A ZPEFM launch should tow a second vehicle without snapping the
        // cable or creating extra momentum, even on a short initial tether.
        Vector3 span{0,8,0}, first{}, second{0,blastSpeed,0};
        float peak=0.f;
        for (int i=0;i<fps;++i) {
            assert(cable.step(span,second-first,dt,delta));
            assert(dot(span,delta)>=0 && length(delta)<=Spring::maxAcceleration*dt+.001f);
            first=first+delta;
            second=second-delta;
            assert(std::abs(first.y+second.y-blastSpeed)<.001f);
            span=span+(second-first)*dt;
            peak=std::max(peak,length(span)-cable.rest);
        }
        assert(peak>8.f && peak<20.f && first.y>60.f && second.y>0.f);
    }
}
