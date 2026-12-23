#include "player_mask.hpp"
#include <cassert>
#include <limits>

void testPlayerMask() {
    using namespace zpefm;
    using mad::PlayerMask;
    const Vector3 root{1250.f,-560.f,12.f};
    const View camera{root,root+Vector3{0,-4,.8f},{0,1,0}};
    const PlayerMask mask{camera};
    // Sample the same sight line at different depths, before and behind
    // each part of the silhouette. Offsets are measured from the player.
    const auto sample=[&](Vector3 local,float depth) {
        return camera.eye+(root+local-camera.eye)*depth;
    };
    for (Vector3 point : {Vector3{},Vector3{0,0,.73f},Vector3{.26f,0,.45f},
                          Vector3{-.26f,0,.45f},Vector3{.12f,0,-.7f},Vector3{-.12f,0,-.7f}}) {
        assert(!mask.hides(sample(point,.75f)));
        assert(mask.hides(sample(point,1.3f)));
        assert(mask.hides(sample(point,8.f)));
    }
    assert(!mask.hides(sample({.38f,0,.45f},2.f)));
    assert(!mask.hides(sample({.25f,0,-.7f},2.f)));
    assert(!mask.hides(sample({0,0,1.f},2.f)));
    assert(!mask.hides(sample({0,0,-1.1f},2.f)));
    const auto besideHead=sample({.18f,0,.73f},2.f);
    assert(!mask.hides(besideHead));
    assert(!mask.hides(besideHead,.04f));
    assert(mask.hides(besideHead,.08f));
    assert(!mask.hides(besideHead,-.04f));

    // The mask follows an orbiting camera and also handles vertical rays.
    const PlayerMask side{View{root,root+Vector3{3.f,0,.45f},{-1,0,0}}};
    assert(side.hides(root+Vector3{-3.f,.52f,.45f}));
    assert(!side.hides(root+Vector3{-3.f,.8f,.45f}));
    const PlayerMask above{View{root,root+Vector3{0,0,4},{0,0,-1}}};
    assert(above.hides(root+Vector3{0,0,-2}));
    assert(!above.hides(root+Vector3{0,0,1.1f}));
    assert(!PlayerMask{View{}}.hides(root));
    const View firstPerson{root,root+Vector3{0,.08f,.73f},camera.aim};
    assert(!PlayerMask{firstPerson}.hides(root+Vector3{0,5,.73f}));
    assert(!mask.hides(camera.eye));
    assert(!mask.hides(camera.eye-camera.aim));
    assert(!mask.hides({std::numeric_limits<float>::quiet_NaN(),0,0}));
    assert(!mask.hides(root,std::numeric_limits<float>::infinity()));
}
