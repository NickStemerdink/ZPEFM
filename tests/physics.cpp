#include "physics.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using namespace zpefm;
    View v{{20,30,4},{20,26,5},View::direction({0,0,0})};
    assert(v.valid() && v.aim.y==1);
    assert(v.depth(v.anchor(false))>7.5f && v.miss(v.anchor(true))<.001f);
    assert(std::abs(View::direction({0,0,1.57079633f}).x+1)<.001f);
    assert(std::abs(View::direction({1.57079633f,0,0}).z-1)<.001f);
    auto invalid=v;
    invalid.aim.z=NAN;
    assert(!invalid.valid());
    for (bool car : {true,false}) for (int fps : {5,15,30,60,144}) {
        auto body=Vector3{23,70,3};
        float step=1.f/fps;
        auto goal=v.anchor(car);
        for (int i=0; i<fps*2; ++i) {
            auto speed=v.pull(body,car,step);
            assert(length(speed)<40.f);
            speed.z-=4.9f*step;
            body=body+speed*step;
            assert(body.y>=goal.y-.001f);
        }
        assert(length(body-goal)<.01f);
        auto turned=v;
        turned.aim=View::direction({.5f,0,-.8f});
        assert(std::abs(length(turned.launch(fullChargeMs))-blastSpeed)<.001f && turned.launch(fullChargeMs).z>50);
        auto down=v;
        down.aim=View::direction({-1,0,0});
        assert(down.anchor(car).z>down.player.z);
        down.aim=View::direction({-1.54f,0,0});
        assert(down.anchor(car).y-down.player.y>(car ? 4.f : 2.f));
        auto reverse=v;
        reverse.aim={0,-1,0};
        reverse.eye={20,34,5};
        for (int i=0;i<fps*2;i++) {
            auto speed=reverse.pull(body,car,step);
            speed.z-=4.9f*step;
            body=body+speed*step;
            assert(length(body-v.player)>(car ? 4.f : 2.f));
        }
        assert(length(body-reverse.anchor(car))<.01f);
    }
    assert(launchSpeed(0)==3.f && launchSpeed(150)<4.4f);
    assert(launchSpeed(800)==39.75f && launchSpeed(1600)==blastSpeed);
    assert(launchSpeed(25000)==blastSpeed);
    for (unsigned ms=1;ms<=fullChargeMs;++ms) assert(launchSpeed(ms)>launchSpeed(ms-1));
    assert(length(v.pull({20,65,4},false,1.f/60.f,true))<9.2f);
    // Short clicks fire at full power. A hold starts at minimum power at 200 ms.
    struct Shot { unsigned elapsed, charge; };
    constexpr Shot shots[]={{0,1600},{25,1600},{199,1600},{200,0},{201,1},{220,20},
                            {1000,800},{1799,1599},{1800,1600},{6000,1600}};
    for (const auto& [ms,charge] : shots) {
        for (bool grip : {true,false}) {
            Trigger t;
            t.update(true,grip,false,1000);
            t.update(true,grip,true,1001);
            assert(!t.fire && t.charging && t.pull==grip);
            t.update(true,grip,true,1001+ms);
            assert(!t.fire && t.charging && t.pull==grip);
            t.update(true,grip,false,1001+ms);
            assert(t.fire && !t.pull && !t.charging && t.chargeMs==charge);
            t.update(true,grip,false,1002+ms);
            assert(!t.fire && !t.pull);
            t.update(true,false,false,1003+ms);
            t.update(true,true,false,1004+ms);
            assert(t.pull);
        }
    }
    Trigger t;
    t.update(true,true,true,15);
    t.update(true,false,true,65);
    t.update(true,false,false,120);
    assert(!t.fire && !t.pull);
    t.update(true,true,true,135);
    t.update(false,true,true,145);
    t.update(true,true,true,150);
    t.update(true,true,false,165);
    assert(!t.pull && !t.fire);
    t.update(true,false,false,180);
    t.update(true,false,true,0xffffff00u);
    t.update(true,false,false,0x100u);
    assert(t.fire && t.chargeMs==312); // 512 ms across timer wrap, including the 200 ms delay.
    std::puts("ZPEFM physics and trigger tests passed");
}
