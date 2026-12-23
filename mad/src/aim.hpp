#pragma once
#include "endpoint.hpp"
#include <limits>

namespace zpefm::mad {

struct Aim {
    End center{}, last{};
    Vector3 offset{};
    unsigned seen=0;
    bool clearMiss=false;
    float depthLimit=0.f;
    Vector3 sampledEye{},sampledAim{};

    // Refresh immediately while turning, even between scheduled probes.
    bool shifted(const View& view) const {
        const auto turn=view.aim-sampledAim,move=view.eye-sampledEye;
        return dot(turn,turn)>.008f*.008f || dot(move,move)>.10f*.10f;
    }

    static bool movable(const End& end) {
        return !end.fixed && end.valid() && (end.body.car() || end.body.kind==Kind::person);
    }

    End remember(End end,const Hit& hit,unsigned now) {
        // The raw centre hit stays available for cutting even when the
        // assisted attachment point moves onto a nearby person or car.
        last={};
        offset={};
        seen=0;
        if (movable(end) && !end.body.patrol && hit.hit[0] && hit.id==end.body.id) {
            last=end;
            seen=now;
            // A person is tethered at the waist, but the sight may have
            // crossed their shoulder. Keep that offset for aiming only.
            if (end.body.kind==Kind::person && inWorld(hit.point) && length(hit.point-end.body.at)<1.4f)
                offset=hit.point-end.body.at;
        }
        return end;
    }

    bool nearby(Ped ped,const View& view,unsigned now) {
        if (!last.valid() || now-seen>140 || !last.sample(ped,view.player) ||
            length(last.point()-view.player)>range || view.depth(last.body.at)<.6f) return false;
        const auto point=last.point()+offset;
        const float depth=view.depth(point);
        // About one degree, capped in world space at the far end of the ray.
        return depth>=.6f && view.miss(point)<std::min(.55f,.018f*depth) &&
               ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(ped,last.body.id,TRUE,FALSE);
    }

    template<class Cast>
    End probe(Ped ped,const View& view,unsigned now,Cast cast,bool click=false) {
        if (!view.valid()) { *this={}; return {}; }
        auto direct=cast(ped,view);
        // A busy shape-test queue can still return a pending ray on the
        // press. Give this click one fresh attempt, never a cached cut.
        if (click && direct.status!=2) direct=cast(ped,view);
        if (direct.status!=2 || (direct.hit[0] &&
            (!inWorld(direct.point) || view.depth(direct.point)<=0))) { *this={}; return {}; }
        sampledEye=view.eye;
        sampledAim=view.aim;
        // Even a protected pedestrian or unlinked vehicle can hide a line.
        // Test against the surface hit by the ray, not the socket or waist.
        depthLimit=direct.hit[0] ? view.depth(direct.point)+.15f : std::numeric_limits<float>::infinity();
        // A ray through a window can report the driver instead of the
        // bodywork. Resolve the vehicle before recording the socket or cut.
        const bool entityHit=direct.hit[0] && exists(direct.id);
        const bool pedHit=entityHit && ENTITY::IS_ENTITY_A_PED(direct.id);
        const auto car=pedHit ? occupiedVehicle(ped,direct.id) : Vehicle{};
        if (car.valid()) direct.id=car;
        const auto end=entityHit && ENTITY::IS_ENTITY_A_VEHICLE(direct.id)
            ? directVehicle(ped,view,direct,car.valid(),click) : pick(ped,view,direct);
        center={};
        clearMiss=!direct.hit[0];
        bool seatOnly=false;
        if (direct.hit[0]) {
            if (!end.valid() || (!end.fixed && direct.id!=end.body.id)) {
                if (click && pedHit && !car.valid())
                    log("MAD | pedestrian click rejected model %016llx mission %d attached %d scenario %d hit %.2f",
                        static_cast<unsigned long long>(model(direct.id)),ENTITY::IS_ENTITY_A_MISSION_ENTITY(direct.id),
                        ENTITY::IS_ENTITY_ATTACHED(direct.id),PED::IS_PED_USING_ANY_SCENARIO(direct.id,FALSE),
                        length(direct.point-view.player));
                return remember({},direct,now);
            }
            center=end;
            // A click between a seated person's knees can hit the bench.
            // Only check just above that spot. Never replace a pole, a
            // vehicle, another person or a protected hit with a side pick.
            if (direct.id.valid() && (!entityHit || !ENTITY::IS_ENTITY_AN_OBJECT(direct.id) ||
                                      streetFixture(model(direct.id))))
                return remember(end,direct,now);
            seatOnly=direct.id.valid() || length(direct.point-view.player)<5.f;
        } else if (end.valid()) return remember(end,direct,now);

        // The centre can miss a body by a few pixels and hit distant scenery.
        // Only accept a visible target clearly in front of that surface.
        const auto inFront=[&](Vector3 point,float margin=.65f) {
            return !direct.hit[0] || view.depth(point)+margin<view.depth(direct.point);
        };
        if (!seatOnly && nearby(ped,view,now) && inFront(last.point()+offset) && inFront(last.body.at))
            return last; // A miss must not refresh seen.

        // Try the horizontal edges first, then the top and bottom of the
        // same narrow cone. A known street fixture keeps its actual hit
        // height. Bare scenery and loose props must still be hit directly.
        for (const auto delta : sightOffsets(view)) {
            const bool upper=delta.z>0.f;
            if (seatOnly && !upper) continue;
            auto side=view;
            const auto direction=view.aim+delta;
            side.aim=direction*(1.f/length(direction));
            const auto hit=cast(ped,side);
            if (hit.status!=2 || !hit.hit[0] || !inWorld(hit.point) ||
                !inFront(hit.point,upper ? 0.f : .65f) || view.depth(hit.point)<.6f ||
                view.miss(hit.point)>.014f*view.depth(hit.point)) continue;
            if (!exists(hit.id) || (seatOnly && !ENTITY::IS_ENTITY_A_PED(hit.id))) continue;
            // A real bodywork hit at the edge of the dot uses the same
            // patrol check as the centre ray. Never infer a patrol car
            // from an aim assist handle, a cached hit or an adjacent rider.
            const bool vehicle=ENTITY::IS_ENTITY_A_VEHICLE(hit.id);
            const auto target=vehicle ? directVehicle(ped,side,hit,false,false) : pick(ped,side,hit);
            if (vehicle && !target.onSurface) continue;
            if (target.fixed) {
                if (!streetFixture(model(hit.id))) continue;
            } else if (!movable(target) || target.body.id!=hit.id) continue;
            // A seated pedestrian can be much closer to the seat back
            // than our usual clearance. Both torso and root must still
            // be in front of it and visible to the player.
            if ((seatOnly || !inFront(hit.point) || !inFront(target.body.at)) &&
                (!upper || !upperSeat(view,direct,hit,target.body))) continue;
            if (view.depth(target.body.at)<.6f ||
                !ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(ped,hit.id,TRUE,FALSE)) continue;
            return remember(target,hit,now);
        }
        return remember(end,direct,now);
    }

    End update(Ped ped,const View& view,unsigned now,bool click=false) {
        return probe(ped,view,now,ray,click);
    }
};

}
