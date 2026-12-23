void testDrawing() {
    using namespace zpefm;
    using namespace zpefm::mad;
    using namespace drawing;
    sim::world={};
    const auto visible=[](Vector3 v) {
        const Point p{v.x,v.y};
        return p.inside() ? p : Point{0,0,false};
    };
    const Vector3 left{-.2f,.496f,1},right{1.2f,.496f,1};
    Span wide{visible(left),visible(right)};
    wide.clip(left,right,visible);
    assert(wide.a.inside() && wide.b.inside() && wide.a.x<.002f && wide.b.x>.998f);
    assert(cableDistance(wide,{})<.001f);
    const Vector3 end{.8f,.496f,1};
    Span partial{visible(left),visible(end)};
    partial.clip(left,end,visible);
    assert(partial.a.inside() && partial.a.x<.002f && partial.b.x==.8f);
    // Every script tick covers exactly the game viewport. This separate
    // script must run even when there are no links or the game is paused.
    struct Finished {};
    const auto previousWait=waitHandler;
    waitHandler=[](DWORD delay) {
        assert(delay==0 && calls.size()==2);
        assert(calls[0].kind==Rect && calls[0].x==0 && calls[0].y==0);
        assert(calls[1].kind==Rect && calls[1].x2==1 && calls[1].y2==1);
        for (const auto& c : calls) assert(c.rgba==1);
        throw Finished{};
    };
    reset();
    try { keepCableSurface(); assert(false); } catch (Finished&) {}
    waitHandler=previousWait;
    reset();
    partial.metres=8.f;
    drawCable(partial,0.f,{});
    constexpr unsigned collar=0x181B1E, gold=0xD5AF68;
    constexpr unsigned charcoal=0x383C40, highlight=0x43474B, selected=0x9CA3A8;
    assert(cable() && onlyGeometry() && calls.front().x<.002f && has(collar));
    assert(!partial.fittingA && partial.fittingB);
    reset();
    Span hidden{visible(left),visible(left)};
    hidden.clip(left,left,visible);
    drawCable(hidden,0.f,{});
    assert(calls.empty() && std::isinf(cableDistance(hidden,{})));
    wide.metres=10.f;
    drawCable(wide,0.f,{});
    assert(!has(collar) && !wide.fittingA && !wide.fittingB);
    reset();

    // A single curved strip per layer. Its silhouette follows the actual
    // diameter, with short rubber collars and one gold mark at the active end.
    Span close{{.16f,.45f},{.79f,.54f}};
    close.metres=4.f;
    close.nearA=close.nearB=3.5f;
    close.sag=.042f;
    drawCable(close,0.f,{},mad::daylight(),false,false,true);
    assert(cable() && has(charcoal) && has(collar) && has(gold));
    for (const auto& c : calls) assert(c.kind==Poly);
    const auto relaxed=calls.front().diameter(0);
    assert(std::abs(relaxed-.085f/3.5f)<.0001f && calls.front().points.size()>8);
    unsigned collars=0, marks=0;
    for (const auto& c : calls) {
        if (c.rgba>>8==collar) {
            ++collars;
            assert(c.diameter(0)<=relaxed*1.09f && c.x2-c.x<.05f);
        }
        if (c.rgba>>8==gold) {
            ++marks;
            assert(c.x>.74f);
        }
    }
    assert(collars==2 && marks==1 && calls.size()<=20);
    reset();
    close.radius=rubberRadius(close.metres,2.f);
    drawCable(close,2.f,{},1.f,true);
    assert(std::abs(calls.front().diameter(0)-relaxed/std::sqrt(2.f))<.0001f);
    assert(has(selected) && !has(charcoal) && !has(0xFFFFFF));
    close.radius=bandRadius;
    reset();
    CLOCK::hour=1;
    drawCable(close,0.f,{},mad::daylight());
    assert(cable() && !has(charcoal) && has(lit(charcoal,0.f)>>8));
    CLOCK::hour=6;
    assert(mad::daylight()==.5f);
    CLOCK::hour=12;
    reset();
    close.hidden=1u;
    drawCable(close,0.f,{},1.f,false,true);
    assert(cable() && !has(gold));
    close.hidden=0;
    reset();
    close.metres=8.5f;
    close.nearB=10.5f;
    for (float u : {.035f,.25f,.5f,.77f,.97f})
        assert(std::abs(close.fraction(close.screenFraction(u))-u)<.00001f);
    drawCable(close,0.f,{},1.f,false,true);
    const auto& shell=calls.front();
    assert(std::abs(shell.diameter(0)-close.width(0))<.0001f);
    assert(std::abs(shell.diameter(shell.points.size()/4-1)-close.width(1))<.0001f);
    assert(std::abs(shell.diameter(0)-3*close.width(1))<.0001f);
    reset();
    // Reverse the anchor order. The diffuse highlight must stay on top.
    Span level{{.1f,.45f},{.9f,.45f}};
    level.sag=0;
    for (int i=0;i<2;++i) {
        drawCable(level,0.f,{});
        assert(has(highlight));
        for (const auto& c : calls) {
            if (c.rgba>>8==highlight) assert(c.y2<.45f && c.y2-c.y>.35f*level.width(0));
            const auto r=c.rgba>>24, g=(c.rgba>>16)&255, b=(c.rgba>>8)&255;
            assert(r<=g && g<=b && b-r<=10 && b<85);
        }
        std::swap(level.a,level.b);
        reset();
    }
    // Screen-edge clipping must not cause a taper in the middle.
    Span diagonal{{0,0},{1,1}};
    diagonal.sag=0;
    drawCable(diagonal,0.f,{});
    assert(calls.front().x<0 && calls.front().x2>1);
    assert(std::abs(calls.front().diameter(0)-diagonal.width(0))<.0001f);
    reset();
    // Two perpendicular halves share a rounded bend. The outside of
    // the elbow must remain solid, even where flat-ended quads would gap.
    Span incoming{{.2f,.5f},{.5f,.5f}},outgoing{{.5f,.5f},{.5f,.8f}};
    incoming.sag=outgoing.sag=0;
    incoming.fittingB=outgoing.fittingA=false;
    const auto contains=[](const Call& c,float x,float y) {
        const auto& p=c.points;
        bool inside=false;
        for (size_t i=0,j=p.size()-2;i<p.size();j=i,i+=2)
            if ((p[i+1]>y)!=(p[j+1]>y) &&
                x<p[i]+(p[j]-p[i])*(y-p[i+1])/(p[j+1]-p[i+1])) inside=!inside;
        return inside;
    };
    for (const auto& segment : {incoming,outgoing}) {
        drawCable(segment,0.f,{});
        const float delta=.32f*segment.width(.5f);
        assert(cable() && contains(calls.front(),.5f+delta/screenAspect,.5f-delta));
        reset();
    }
    sight(neutral);
    assert(onlyGeometry() && has(neutral>>8) && !cable());
    for (const auto& c : calls) {
        assert(std::abs(c.x-.5f)<.0023f && std::abs(c.x2-.5f)<.0023f);
        assert(std::abs(c.y-.5f)+c.width*.5f<=.004f);
        if (c.rgba==neutral && c.y==.5f)
            assert((c.x2-c.x)*1920.f>=5.f);
    }
    reset();
    drawCable(close,0.f,{},1.f,false,true);
    sight(cutting);
    save();
    reset();

    // A cable crossing a torso must disappear only on the far side.
    const View cameraView{sim::origin,sim::origin+Vector3{0,-4,.3f},{0,1,0}};
    const PlayerMask playerMask{cameraView};
    Span strand{{.25f,.5f},{.75f,.5f}};
    strand.from=sim::origin+Vector3{-3,4,.3f};
    strand.to=sim::origin+Vector3{3,4,.3f};
    strand.sag=0;
    drawCable(strand,0.f,playerMask);
    assert(!calls.empty() && cableDistance(strand,playerMask)>cutRadius);
    for (const auto& c : calls) assert(c.x2<.48f || c.x>.52f);
    reset();
    strand.from.y=strand.to.y=sim::origin.y-2.f;
    assert(cableDistance(strand,playerMask)<.001f);
    strand.hidden=1u<<4;
    assert(cableDistance(strand,playerMask)>cutRadius);
    strand.hidden=0;
    sim::world.wall=true;
    const auto normal=camera(sim::player);
    strand.from={17,48,5};
    strand.to={23,48,5};
    strand.checkOcclusion(sim::player,normal,4);
    assert(strand.covered(.5f) && cableDistance(strand,{})>cutRadius);
    auto shift=[&](Vector3 delta,View view) {
        const auto first=strand.from+delta,last=strand.to+delta;
        strand.update(project(first),project(last),first,last,view,0.f,true);
    };
    shift({.02f,0,0},normal);
    assert(strand.covered(.5f)); // Keep the sample through small movement.
    shift({1,0,0},normal);
    assert(!strand.covered(.5f));
    strand.checkOcclusion(sim::player,normal,4);
    assert(strand.covered(.5f));
    auto moved=normal;
    moved.eye.x+=.7f;
    shift({},moved);
    assert(!strand.covered(.5f));
    strand.checkOcclusion(sim::player,normal,4);
    sim::world.wall=sim::world.ray=false;
    strand.checkOcclusion(sim::player,normal,4);
    assert(!strand.covered(.5f));
    sim::world={};
    // The clipping plane creates no new fitting. A car in front of this
    // sample only gets the socket exception at the actual attachment.
    strand.from=sim::world.pos+Vector3{0,6,0};
    strand.fittingA=true;
    strand.checkOcclusion(sim::player,normal,0,sim::body);
    assert(!strand.covered(0));
    strand.fittingA=false;
    strand.checkOcclusion(sim::player,normal,0,sim::body);
    assert(strand.covered(0));
    sim::world.car=true;
    const Vector3 ahead{17,56,5},across{23,56,5};
    const auto refresh=[&](unsigned now) {
        strand.update(project(ahead),project(across),ahead,across,normal,0,true,now);
    };
    refresh(40);
    strand.checkOcclusion(sim::player,normal,4);
    refresh(300);
    assert(strand.covered(.5f)); // A stationary car is still there.
    sim::world.pos.x+=2;
    refresh(510);
    assert(strand.covered(.5f));
    refresh(550);
    assert(!strand.covered(.5f)); // No camera movement or new probe required.
    sim::world={};

    // Neither endpoint fits the screen. The same visible strand must
    // survive a weapon change and still be selectable across the sight.
    Network net;
    End first{},last{};
    first.fixed=last.fixed=true;
    first.body.at=sim::origin+Vector3{-80.f,0,4.f};
    last.body.at=sim::origin+Vector3{80.f,0,4.f};
    melee::Frame frame{sim::player,{},500,500,melee::Phase::holstered,0,0};
    assert(net.connect(first,last,frame.now));
    net.update(frame,true);
    assert(cable() && onlyGeometry() && has(charcoal) && !has(selected));
    assert(net.links[0].spans[0].drop==0 && !net.links[0].spans[0].fittingA);
    reset();
    frame.phase=melee::Phase::equipped;
    End air{};
    net.update(frame,true,&air);
    assert(net.canCut && has(selected) && !has(0xFFFFFF));
    End wall{};
    wall.fixed=true;
    wall.body.at=sim::eye+Vector3{0,2,0};
    assert(!net.update(frame,true,&wall,true) && !net.canCut && net.links.size()==1);
    reset();
    assert(net.update(frame,true,&air,true) && net.links.empty() && calls.empty());

    // Measure the software renderer's work on a dense set of fixed cables.
    // Keep the selected sleeve and every collision span, including on cut.
    sim::world.ray=false;
    for (unsigned i=0;i<54;++i) {
        first.body.at=sim::eye+Vector3{-7.f-(i%8)*.58f,5.f+(i/8)*1.5f,.5f};
        last.body.at=sim::eye+Vector3{5.f+(i%8)*.85f,10.f+(i/8)*1.1f,1.3f};
        assert(net.connect(first,last,frame.now));
    }
    frame.now+=20;
    net.update(frame,true,&air);
    assert(net.canCut && net.links.size()==54 && has(collar) && has(selected));
    assert(calls.size()>=54 && calls.size()<=300);
    for (const auto& link : net.links) {
        const auto& span=link.spans[0];
        assert(span.visible() && span.drop==0 && span.nearSight());
    }
    assert(net.update(frame,true,&air,true) && net.links.size()==53);
    reset();
    sim::world={};
}
