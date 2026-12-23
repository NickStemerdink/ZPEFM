#pragma once
#include "target.hpp"
#include "streetlight.hpp"

namespace zpefm::mad {

struct End {
    Target body{};
    bool fixed=false;
    // Keep velocity sampling at the centre of mass. Paint and measure the
    // cable at the actual point hit on the bodywork as it turns and moves.
    Vector3 local{}, contact{};
    bool onSurface=false;
    Vector3 point() const { return onSurface ? contact : body.at; }
    const char* label() const { return fixed ? "ANCHOR" : body.label(); }
    void atHit(Vector3 hit) {
        if (fixed || !body.id.valid() || body.actor() || !inWorld(hit) ||
            length(hit-body.at)>(body.car() ? 12.f : 4.f)) return;
        local=ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(body.id,hit);
        if (!inWorld(local)) return;
        contact=ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(body.id,local);
        onSurface=inWorld(contact) && length(contact-hit)<.15f;
    }
    bool valid() const { return fixed || body.id.valid(); }
    bool same(const End& other) const {
        if (fixed || other.fixed)
            return fixed && other.fixed && length(body.at-other.body.at)<.35f;
        return body.id==other.body.id && body.key==other.body.key;
    }
    bool sample(Ped player,Vector3 origin,bool* transient=nullptr) {
        if (!fixed) {
            if (const auto reason=body.rejection(player,transient)) {
                if (transient && !*transient)
                    log("MAD | endpoint lost %s %016llx, %s",body.label(),body.key,reason);
                return false;
            }
            body.at=ENTITY::GET_ENTITY_COORDS(body.id,FALSE);
            if (onSurface) {
                contact=ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(body.id,local);
                if (!inWorld(contact) || length(contact-body.at)>(body.car() ? 12.f : 4.f))
                    return false;
            }
        }
        // Keep watching after a shot leaves the selection range, but never
        // pull an entity back from a distant or unloaded part of the map.
        return inWorld(body.at) && length(body.at-origin)<140.f;
    }
};

// Share vehicle eligibility with ZPEFM. A window hit or a bumper beyond
// centre range needs a verified socket to keep the cable on this vehicle.
inline End directVehicle(Ped player,const View& view,const Hit& hit,bool occupant,bool click) {
    End end{directCar(player,view,hit,occupant,click,Selector::mad)};
    if (!end.valid()) return {};
    end.atHit(hit.point);
    if (!end.onSurface && (occupant || length(end.body.at-view.player)>range)) return {};
    return end;
}

inline End pick(Ped ped,const View& view,const Hit& hit) {
    if (hit.status!=2) return {};
    const bool surface=hit.hit[0] && inWorld(hit.point) && view.depth(hit.point)>=.7f &&
                       length(hit.point-view.player)<=range;
    // Map fixtures can report a valid model but fail IS_ENTITY_AN_OBJECT.
    // Pin scenery in world space. Never activate or move the hit entity.
    bool fixed=surface && !hit.id.valid();
    if (surface && exists(hit.id) && !ENTITY::IS_ENTITY_A_MISSION_ENTITY(hit.id) &&
        !ENTITY::IS_ENTITY_ATTACHED(hit.id) && !ENTITY::IS_ENTITY_A_PED(hit.id)) {
        fixed=streetFixture(model(hit.id)) ||
            (ENTITY::IS_ENTITY_AN_OBJECT(hit.id) && ENTITY::IS_ENTITY_STATIC(hit.id) &&
             !ENTITY::DOES_ENTITY_HAVE_PHYSICS(hit.id));
    }
    if (fixed) {
        End anchor{};
        anchor.fixed=true;
        anchor.body.at=hit.point;
        return anchor;
    }
    // A protected or despawned actor must never turn into a world anchor.
    End target{acquire(ped,view,hit),false};
    if (target.body.car() && playerVehicle(ped,target.body.id)) return {};
    // The game's aim assist can name a breakable pole on a miss. Without
    // the surface hit there is no attachment height and waking the pole
    // as a loose prop would pull it out of the street.
    if (target.body.kind==Kind::object && streetFixture(target.body.key)) return {};
    if (surface && target.valid() && hit.id==target.body.id) target.atHit(hit.point);
    return target;
}

inline End pick(Ped ped,const View& view) {
    return pick(ped,view,ray(ped,view));
}

}
