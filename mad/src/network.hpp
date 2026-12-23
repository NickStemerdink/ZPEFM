#pragma once
#include "spring.hpp"
#include "drag.hpp"
#include "cable_render.hpp"
#include "depth.hpp"
#include "melee.hpp"
#include "endpoint.hpp"
#include "barrier.hpp"
#include "traffic.hpp"
#include "player_spring.hpp"
#include <vector>

namespace zpefm::mad {

struct Node {
    End end{};
    Vector3 velocity{}, push{}, travel{};
    unsigned sampled=0,unavailable=0;
    bool waiting=false,seated=false,gripNeighbour=false;
    unsigned seatExit=0;
    size_t remap=0;
    bool live=false, ready=false, tracked=false;
    Point screen{};
    Drag drag{};
    int pelvis=-1;
    Vector3 waist{};
    bool hasWaist=false;

    // A prone animation can leave the entity origin at standing height.
    // Follow the visible belt while keeping animation out of the spring.
    Vector3 socket() const { return hasWaist ? waist : end.point(); }
    void sampleSocket(bool visible) {
        const auto& body=end.body;
        hasWaist=false;
        if (!end.fixed && body.kind==Kind::person && !waiting) {
            if (pelvis==-1) {
                constexpr int skelPelvis=static_cast<int>(0x8133DE19u);
                const int index=PED::GET_PED_BONE_INDEX(body.id,skelPelvis);
                pelvis=index>0 && index<2048 ? index : -2;
            }
            if (pelvis>0) {
                waist=ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(body.id,pelvis);
                hasWaist=inWorld(waist) && length(waist-body.at)<1.5f;
            }
        }
        if (visible) screen=project(socket());
    }

    void update(Ped ped,Vector3 origin,unsigned now,bool visible,Entity held={}) {
        const auto previous=end.body.at, oldSocket=end.point();
        const bool seen=live && !waiting;
        bool transient=false;
        live=end.sample(ped,origin,&transient);
        seated=false;
        if (transient && ENTITY::IS_ENTITY_ATTACHED(end.body.id) &&
            !ENTITY::IS_ENTITY_A_MISSION_ENTITY(end.body.id) && !enteringVehicle(end.body.id) &&
            seatedAtProp(end.body.id)) {
            // A linked pedestrian may sit down again. Track the waist
            // while seated and ask for an exit only when the line pulls.
            end.body.at=ENTITY::GET_ENTITY_COORDS(end.body.id,FALSE);
            live=seated=inWorld(end.body.at) && length(end.body.at-origin)<140.f;
            transient=false;
        }
        push={};
        drag.towing={};
        const unsigned elapsed=now-sampled;
        sampled=now;
        // A brief state change at either end of a gripped line pauses
        // tension. Never estimate velocity across the interruption.
        if (transient && (waiting || held==end.body.id || gripNeighbour)) {
            if (!waiting) {
                unavailable=now;
                log("MAD | endpoint paused %s %016llx",end.body.label(),end.body.key);
            }
            waiting=true;
            end.body.at=ENTITY::GET_ENTITY_COORDS(end.body.id,FALSE);
            live=now-unavailable<Pickup::grace && inWorld(end.body.at) && length(end.body.at-origin)<140.f;
            ready=tracked=false;
            velocity=travel={};
            if (live) sampleSocket(visible);
            else log("MAD | endpoint unavailable %016llx after %u ms",end.body.key,now-unavailable);
            return;
        }
        ready=live && !waiting && elapsed>0 && elapsed<=100;
        if (live && waiting) log("MAD | endpoint resumed %016llx after %u ms",end.body.key,now-unavailable);
        waiting=false;
        // Identical transforms can still be valid for player contact even
        // when there is no reliable velocity for a force update.
        tracked=seen && live && elapsed>0 && elapsed<=120;
        travel=(tracked || ready) && !end.fixed ? end.point()-oldSocket : Vector3{};
        if (!live) return;
        if (!ready || end.fixed) velocity={};
        else {
            // Recover direction from actual displacement. The SDK has a
            // scalar speed getter, but no typed world velocity getter.
            const auto travel=end.body.at-previous;
            const float distance=length(travel);
            const float speed=ENTITY::GET_ENTITY_SPEED(end.body.id);
            if (!std::isfinite(speed) || speed<0 || speed>230.f ||
                distance>2.f+.25f*elapsed) {
                log("MAD | endpoint motion rejected %016llx, %.2f m in %u ms, %.2f m/s",
                    end.body.key,distance,elapsed,speed);
                live=false;
                return;
            }
            if (distance>.0001f) velocity=travel*(speed/distance);
            else if (speed<.1f) velocity={};
            else ready=false; // Repeated transform. Do not overwrite momentum.
        }
        sampleSocket(visible);
    }

    // Effective mass in pedestrian units, keeping the previous car/prop ratio.
    static float mass(const Target& body) {
        return body.car() ? 20.f : body.actor() ? 1.f : 7.f;
    }

    float inverseMass(Entity held,Vehicle driver) const {
        if (end.fixed || end.body.id==held || end.body.id==driver) return 0.f;
        return 1.f/mass(end.body);
    }

    void apply(float dt,const melee::Frame& frame) {
        const float amount=length(push);
        if (!live || !ready || end.body.id==frame.held || amount<.002f) return;
        const auto& body=end.body;
        const auto force=push*std::min(1.f,Spring::maxAcceleration*dt/amount);
        // Some bystanders use a scenario without being attached to the seat.
        // Leave both kinds alone on connection and request an exit on tension.
        if (seated || (body.kind==Kind::person && body.upright() &&
                       PED::IS_PED_USING_ANY_SCENARIO(body.id,FALSE))) {
            if (amount>26.f*dt && (!seatExit || frame.now-seatExit>1000)) {
                auto sitter=body;
                sitter.seat=seated;
                if (sitter.valid(frame.player)) {
                    sitter.activate();
                    seatExit=frame.now;
                }
            }
            return;
        }
        if (body.kind==Kind::person) {
            if (!ENTITY::IS_ENTITY_DEAD(body.id)) {
                drag.apply(body,frame,velocity,force,dt,hasWaist && waist.z<body.at.z-.5f);
                return;
            }
            // A sleeping body still needs waking, but no fall task or health changes.
            drag.wakeOnPull(body,frame.now,amount,dt);
        }
        // Keep the existing collision-checked step for walking animals.
        if (body.upright()) {
            body.step(force*std::min(.04f,std::min(.32f,14.f*dt)/std::max(.01f,length(force))));
            return;
        }
        const auto result=velocity+force;
        const float speed=length(result);
        if (std::isfinite(speed))
            ENTITY::SET_ENTITY_VELOCITY(body.id,result*std::min(1.f,175.f/std::max(speed,.01f)));
    }
};

struct Network {
    struct Cable {
        size_t a,b;
        Spring spring;
        Impact impact{};
        Vibration vibration{};
        uint64_t serial=0;
        unsigned probeIndex=0,rayIndex=0;
        float vibrationU=.5f;
        Span spans[2]{};
        int count=1;
        float stretch=0;

        unsigned nextStation=0;
        void projectCable(const Node& start,const Node& end,const View& view,unsigned now,
                          const PlayerSpring* walkingHit=nullptr) {
            const auto from=start.socket(), to=end.socket();
            Vector3 bend{};
            const bool yielding=walkingHit && !impact.active() && walkingHit->deflect(serial,
                Band(from,to,length(to-from)-spring.rest,start.end.fixed && end.end.fixed),bend);
            if (impact.active()) bend=impact.bend();
            else if (dot(vibration.offset,vibration.offset)>0)
                vibration.center=Band(from,to,length(to-from)-spring.rest,
                    start.end.fixed && end.end.fixed).point(vibrationU);
            const int nextCount=impact.active() || yielding || vibration.sample(now,bend) ? 2 : 1;
            if (nextCount!=count) spans[0].hidden=spans[1].hidden=0;
            count=nextCount;
            const float distance=count==2 ? length(bend-from)+length(to-bend) : length(to-from);
            stretch=distance-spring.rest;
            if (count==1) {
                spans[0].update(start.screen,end.screen,from,to,view,stretch,start.end.fixed && end.end.fixed,now);
            } else {
                const auto p=project(bend);
                spans[0].update(start.screen,p,from,bend,view,stretch,true,now);
                spans[1].update(p,end.screen,bend,to,view,stretch,true,now);
                spans[0].radius=spans[1].radius=rubberRadius(distance,stretch);
                spans[0].fittingB=spans[1].fittingA=false;
            }
        }

        bool probe(Ped player,const View& view,Entity first,Entity last) {
            for (int i=0;i<count;++i) {
                const unsigned n=nextStation++%(Span::stations*count);
                const unsigned part=n%count;
                auto& line=spans[part];
                if (!line.visible()) continue;
                line.checkOcclusion(player,view,station(n/count),
                    part==0 ? first : Entity{},part+1==unsigned(count) ? last : Entity{});
                return true;
            }
            return false;
        }
    };
    std::array<Flight,8> flights{};
    std::array<Passer,12> passers{};
    uint64_t nextSerial=0;
    float strike=0;
    Contacts contacts{};
    Trips trips{};
    Entity pinnedPerson{};
    Traffic traffic{};
    PlayerSpring walker{};
    size_t cursor=0, volumeCursor=0, sightCursor=0, winch=0;
    PlayerMask mask{};
    std::vector<Node> nodes;
    std::vector<Cable> links;
    bool reelArmed=false, reeling=false;

    bool canCut=false;

    bool attached(const End& end) const {
        return end.valid() && std::any_of(nodes.begin(),nodes.end(),
            [&](const Node& n) { return n.end.same(end); });
    }

    void stopReel() { reelArmed=reeling=false; }

    void armReel(const End& focus={}) {
        stopReel();
        for (size_t i=links.size();i>0;--i) {
            const auto& link=links[i-1];
            const auto& a=nodes[link.a].end;
            const auto& b=nodes[link.b].end;
            if (focus.valid() && !focus.same(a) && !focus.same(b)) continue;
            winch=i-1;
            reelArmed=!a.fixed || !b.fixed;
            return;
        }
    }

    // A junction has one socket shared by all strands. Measure a new
    // spring from the existing socket, not from a second hit on the car.
    End snapAnchor(End aim) const {
        if (!aim.valid()) return {};
        if (aim.fixed) {
            // Two nearby junctions can have overlapping snap areas. Use
            // the closest fitting regardless of the order of the links.
            const End* closest=&aim;
            float best=std::numeric_limits<float>::infinity();
            for (const auto& node : nodes) if (aim.same(node.end)) {
                const float distance=length(aim.point()-node.end.point());
                if (distance<best) { best=distance; closest=&node.end; }
            }
            return *closest;
        }
        for (const auto& node : nodes) {
            if (!aim.same(node.end)) continue;
            aim.onSurface=node.end.onSurface;
            if (aim.onSurface) {
                aim.local=node.end.local;
                aim.contact=ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(aim.body.id,aim.local);
                if (!inWorld(aim.contact) || length(aim.contact-aim.body.at)>(aim.body.car() ? 12.f : 4.f)) return {};
            }
            break;
        }
        return aim;
    }

    bool accepts(const End& a,const End& b) const {
        if (!a.valid() || !b.valid() || a.same(b) || length(b.point()-a.point())<.65f)
            return false;
        for (const auto& link : links) {
            const auto& first=nodes[link.a].end;
            const auto& second=nodes[link.b].end;
            if ((a.same(first) && b.same(second)) || (a.same(second) && b.same(first))) return false;
        }
        return true;
    }

    size_t add(const End& end,unsigned now) {
        for (size_t i=0;i<nodes.size();++i)
            if (nodes[i].end.same(end)) return i;
        nodes.emplace_back();
        auto& node=nodes.back();
        node.end=end;
        node.sampled=now;
        if (!end.fixed) {
            // A slack link should not make a seated pedestrian stand up
            // and immediately re-enter their seat. Recheck the attachment
            // in update() and request an exit only under actual tension.
            if (node.end.body.seat) {
                node.end.body.seat=false;
                node.seated=true;
            } else if (node.end.body.kind!=Kind::person) node.end.body.activate();
        }
        return nodes.size()-1;
    }

    bool connect(End a,End b,unsigned now) {
        if (!accepts(a,b)) return false;
        // Reserve both arrays before activating a body. Allocation failures
        // must never leave half a link or cross the plugin boundary.
        try {
            if (nodes.size()+2>nodes.capacity())
                nodes.reserve(std::max(nodes.size()+2,nodes.capacity()*2));
            if (links.size()==links.capacity())
                links.reserve(std::max(size_t{1},links.capacity()*2));
        } catch (const std::exception&) {
            logLine("MAD | unable to allocate a cable");
            return false;
        }
        const float distance=length(b.point()-a.point());
        links.push_back({add(a,now),add(b,now),Spring{distance}});
        links.back().serial=++nextSerial;
        log("MAD | link %zu length %.2f m %s to %s",links.size(),distance,
            a.fixed ? "ANCHOR" : a.body.label(),b.fixed ? "ANCHOR" : b.body.label());
        return true;
    }

    // Prefer a direct hit on a linked body. At a junction, peel off the
    // newest cable first. Between endpoints use the displayed curve.
    size_t underSight(const End& aim,float depthLimit) const {
        size_t best=links.size();
        if (depthLimit<=0.f) return best;
        const auto direct=aim.fixed ? snapAnchor(aim) : aim;
        float nearest=cutRadius;
        float front=std::numeric_limits<float>::infinity();
        for (size_t i=links.size();i>0;--i) {
            const auto& link=links[i-1];
            const auto& a=nodes[link.a];
            const auto& b=nodes[link.b];
            if (!a.live || !b.live) continue;
            if (direct.valid() && (direct.same(a.end) || direct.same(b.end))) return i-1;
            for (int j=0;j<link.count;++j) {
                const auto& line=link.spans[j];
                if (!line.nearSight()) continue;
                float depth;
                const auto distance=cableDistance(line,mask,depthLimit,&depth);
                // Where the two rubber surfaces overlap, both screen
                // distances are zero. Cut the one in front.
                if (distance<nearest || (best!=links.size() && distance==nearest && depth<front)) {
                    best=i-1;
                    nearest=distance;
                    front=depth;
                }
            }
        }
        return best;
    }

    // Only compact after cuts or broken links. Reuse the live flag once all
    // sampling is complete and renumber both endpoints before moving nodes.
    void compact() {
        for (auto& node : nodes) node.live=false;
        for (const auto& link : links) nodes[link.a].live=nodes[link.b].live=true;
        size_t kept=0;
        for (auto& node : nodes)
            if (node.live) node.remap=kept++;
        for (auto& link : links) {
            link.a=nodes[link.a].remap;
            link.b=nodes[link.b].remap;
        }
        for (size_t i=0;i<nodes.size();++i)
            if (nodes[i].live && nodes[i].remap!=i) nodes[nodes[i].remap]=nodes[i];
        nodes.resize(kept);
    }

    bool freeBody(Entity id,const melee::Frame& f,Vehicle driver) const {
        if (!id.valid() || id==driver || id==f.held || id==f.player || id==pinnedPerson) return false;
        for (const auto& node : nodes)
            if (!node.end.fixed && id==node.end.body.id) return false;
        return true;
    }

    bool caught(Entity id) const {
        return std::any_of(links.begin(),links.end(),[&](const Cable& link){
            return link.impact.body.id==id;
        });
    }

    Flight* tracking(Entity id) {
        for (auto& path : flights) if (path.body.id==id) return &path;
        return nullptr;
    }

    // One trajectory per body. Limit work when many vehicles are moving,
    // keeping the freshest throws without imposing a cable count limit.
    Flight& follow(const Target& target,unsigned now) {
        auto* slot=tracking(target.id);
        if (!slot) {
            slot=&flights.front();
            for (auto& path : flights) {
                if (!path.body.id.valid()) { slot=&path; break; }
                if (now-path.seen>now-slot->seen) slot=&path;
            }
        }
        *slot={};
        slot->body=target;
        slot->sampled=slot->seen=now;
        return *slot;
    }

    void rebound(Cable& link,Vector3 a,Vector3 b,Vector3 player,unsigned now) {
        const auto& hit=link.impact;
        const float speed=length(hit.spring.incoming);
        link.vibrationU=hit.u;
        link.vibration.start(a,b,hit.contact,hit.spring.incoming,now);
        if (length(hit.contact-player)<=55.f && !hit.body.actor())
            strike=std::max(strike,speed);
        if (speed<3.f || hit.body.actor()) return;
        auto& next=follow(hit.body,now);
        next.source=link.serial;
        next.contact=hit.contact;
        next.departure=hit.spring.incoming*(-1.f/speed);
    }

    Band shape(const Cable& link) const {
        const auto& a=nodes[link.a].end;
        const auto& b=nodes[link.b].end;
        return {a.point(),b.point(),length(b.point()-a.point())-link.spring.rest,a.fixed && b.fixed};
    }

    void resolve(Cable& link,const melee::Frame& f,Vehicle driver,Vector3 player,
                 const Vector3* previous=nullptr,float fraction=1.f) {
        auto& hit=link.impact;
        auto& a=nodes[link.a];
        auto& b=nodes[link.b];
        if (!freeBody(hit.body.id,f,driver)) { hit={}; return; }
        const float u=hit.u;
        const auto band=shape(link);
        const float mass=Node::mass(hit.body);
        Support lane;
        lane.velocity=a.velocity*(1-u)+b.velocity*u;
        lane.a=mass*(1-u)*a.inverseMass(f.held,driver);
        lane.b=mass*u*b.inverseMass(f.held,driver);
        lane.share=1.f/(1.f+(1-u)*lane.a+u*lane.b);
        const bool active=hit.advance(f,band.tangent(u),lane,contacts,previous,fraction);
        if (a.inverseMass(f.held,driver)>0) a.push=a.push+hit.reaction*hit.support.a;
        if (b.inverseMass(f.held,driver)>0) b.push=b.push+hit.reaction*hit.support.b;
        if (active) return;
        if (hit.tripped && trips.start(hit.body,f,hit.spring.incoming)) {
            contacts.take(hit.body.id,f.now);
            link.vibrationU=u;
            const auto across=hit.spring.incoming;
            link.vibration.start(band.a,band.b,hit.contact,across*(28.f/length(across)),f.now);
            logLine("MAD | pedestrian tripped");
        } else if (hit.released) rebound(link,band.a,band.b,player,f.now);
        hit={};
    }

    // Neither a wide cast nor a first sighting of a walking actor owns
    // the spring. Wait until relative motion confirms an actual crossing.
    void observe(uint64_t serial,const Target& target,unsigned now,bool touched) {
        Passer* slot=nullptr;
        for (auto& p : passers) {
            if (p.serial==serial && p.path.body.id==target.id && p.path.body.key==target.key) {
                p.path.seen=now;
                p.touched|=touched;
                return;
            }
            if (!p.serial || !slot || now-p.path.seen>now-slot->path.seen) slot=&p;
        }
        *slot={};
        slot->serial=serial;
        slot->path.body=target;
        slot->path.seen=slot->path.sampled=now;
        slot->touched=touched;
    }

    void crossings(const melee::Frame& f,Vehicle driver,Vector3 player) {
        for (auto& p : passers) {
            if (!p.serial) continue;
            auto& path=p.path;
            const auto id=path.body.id;
            auto link=std::find_if(links.begin(),links.end(),
                [&](const Cable& candidate){ return candidate.serial==p.serial; });
            if (link==links.end() || f.now-path.seen>550 || !contacts.ready(id,f.now) ||
                tracking(id) || !freeBody(id,f,driver) || caught(id) || !path.update(f) ||
                (path.body.actor() && !path.body.upright())) {
                p={};
                continue;
            }
            const bool touched=p.touched;
            p.touched=false;
            if (link->impact.active()) continue;
            const auto band=shape(*link);
            Vector3 point{};
            float fraction=2.f;
            if (!path.sweep(band,nodes[link->a].travel,nodes[link->b].travel,
                            point,fraction,path.body.actor(),touched)) continue;
            link->impact.catchBody(path.body,point,f.now,band.nearest(point));
            link->impact.elapsed=path.elapsed;
            resolve(*link,f,driver,player,&path.from,fraction);
            p={};
        }
    }

    // Verify a cast against the current curve. A late reply cannot act
    // on a replacement link or a band which has moved away.
    void consider(Cable& link,const Hit& hit,const melee::Frame& f,Vehicle driver,bool scout=false) {
        if (link.impact.active() || hit.status!=2 || !hit.hit[0] || !inWorld(hit.point) ||
            !freeBody(hit.id,f,driver) || caught(hit.id) || !contacts.ready(hit.id,f.now)) return;
        auto* path=tracking(hit.id);
        if (path && (path->source==link.serial || path->seen==f.now)) return;
        const auto band=shape(link);
        const float u=band.nearest(hit.point);
        const auto point=band.point(u);
        if (length(point-hit.point)>band.radius+(scout ? 2*Traffic::reach+.12f : .28f)) return;
        const auto target=passingBody(hit.id,f.player);
        if (!target.id.valid() || (target.actor() && !target.upright())) return;
        const float speed=ENTITY::GET_ENTITY_SPEED(hit.id);
        if (!(speed>=0 && speed<=200.f)) return;
        const auto movement=nodes[link.a].velocity*(1-u)+nodes[link.b].velocity*u;
        if ((!target.actor() && speed+length(movement)<.65f) ||
            (target.kind==Kind::object && speed<3.f)) return;
        // Body origins can be a long way from a bumper, but never accept
        // a delayed result for a body teleported well beyond its hit.
        if (length(target.at-hit.point)>(target.actor() ? 1.5f : target.car() ? 12.f : 4.f)) return;
        if (scout || (target.actor() && !path)) {
            if (!path && (target.actor() || target.car())) observe(link.serial,target,f.now,!scout);
            return;
        }
        if (path) *path={};
        link.vibration={};
        link.impact.catchBody(target,point,f.now,u);
    }

    void barriers(const melee::Frame& f,Vehicle driver,Entity direct,Vector3 player) {
        if (links.empty()) {
            flights={};
            passers={};
            contacts={};
            traffic={};
            cursor=volumeCursor=0;
            return;
        }
        const auto launch=f.held.valid() ? f.held : direct;
        if (launch.valid() && !caught(launch)) {
            const auto body=passingBody(launch,f.player);
            if (body.id.valid()) follow(body,f.now);
        }
        // Sweep every recent trajectory over the moving curve. Only the
        // first crossing along the path receives the hit.
        for (auto& flight : flights) {
            const auto id=flight.body.id;
            if (!id.valid() || (id==f.held && flight.sampled==f.now)) continue;
            if (!flight.update(f) || !freeBody(id,f,driver) || caught(id)) {
                flight={};
                continue;
            }
            if (!flight.elapsed) continue;
            Cable* first=nullptr;
            float fraction=2.f;
            Vector3 point{};
            for (auto& link : links) {
                if (link.impact.active() || link.serial==flight.source) continue;
                if (flight.sweep(shape(link),nodes[link.a].travel,nodes[link.b].travel,
                                 point,fraction)) first=&link;
            }
            if (!first) continue;
            first->vibration={};
            first->impact.catchBody(flight.body,point,f.now,shape(*first).nearest(point));
            first->impact.elapsed=flight.elapsed;
            resolve(*first,f,driver,player,&flight.from,fraction);
            flight={};
        }
        crossings(f,driver,player);
        traffic.collect(f.now,Traffic::read,[&](uint64_t serial,const Hit& hit,bool scout){
            for (auto& link : links) if (link.serial==serial) {
                consider(link,hit,f,driver,scout);
                break;
            }
        });
        // Round-robin independently. With four links and a shared
        // cursor, only the first two would ever receive a fallback ray.
        for (size_t i=0;i<Traffic::budget;++i) {
            if (volumeCursor>=links.size()) volumeCursor=0;
            auto& link=links[volumeCursor++];
            if (link.impact.active()) continue;
            const auto band=shape(link);
            if (length(band.b-band.a)<.4f) continue;
            if (!traffic.submit(link.serial,f.now,band,link.probeIndex,[&](Vector3 a,Vector3 b,float radius) {
                return Traffic::cast(f.player,a,b,radius);
            })) break;
            ++link.probeIndex;
        }
        unsigned rays=0;
        for (size_t i=0;i<links.size() && rays<2;++i) {
            if (cursor>=links.size()) cursor=0;
            auto& link=links[cursor++];
            if (link.impact.active()) continue;
            const auto band=shape(link);
            const float distance=length(band.b-band.a);
            if (distance<.4f) continue;
            ++rays;
            const unsigned sample=link.rayIndex++;
            const float edge=std::min(.15f,.2f/distance);
            auto a=band.point(edge), b=band.point(1-edge);
            if (band.drop>band.radius || sample%3==2) {
                const auto part=Traffic::section(band,band.drop>band.radius ? sample : sample/3);
                a=part.a;
                b=part.b;
            } else if (sample%3==1) std::swap(a,b);
            consider(link,trace(f.player,a,b),f,driver);
        }
    }

    void walk(const melee::Frame& f,Vector3 player,bool enabled) {
        if (!enabled || !inWorld(player)) { walker={}; return; }
        const auto previous=walker.previous;
        const unsigned elapsed=f.now-walker.sampled;
        if (walker.ready && !elapsed) return;
        const bool continuous=walker.ready && elapsed<=120 && length(player-previous)<.35f+.017f*elapsed;
        walker.sampled=f.now;
        walker.previous=player;
        walker.ready=true;
        walker.correction={};
        const auto travel=player-previous;
        const float seconds=.001f*elapsed;
        if (!continuous || length(travel)>seconds*13.f+.03f ||
            std::abs(travel.z)>seconds*3.f+.04f) { walker.serial=0; return; }
        const auto usable=[&](const Cable& link) {
            const auto& a=nodes[link.a];
            const auto& b=nodes[link.b];
            return a.tracked && b.tracked && a.live && b.live && !link.impact.active();
        };
        if (walker.serial) {
            if (!walking(f.player)) { walker={}; return; }
            for (const auto& link : links) if (link.serial==walker.serial) {
                if (usable(link) && walker.constrain(shape(link),travel,seconds)) return;
                break;
            }
            walker.serial=0;
        }
        // Reconstruct the previous band from its socket travel. Skip new
        // links until both ends have been observed on two consecutive ticks.
        const Cable* selected=nullptr;
        for (const auto& link : links) {
            if (!usable(link)) continue;
            const auto& a=nodes[link.a];
            const auto& b=nodes[link.b];
            const auto band=shape(link);
            const auto from=band.a-a.travel,to=band.b-b.travel;
            const Band before(from,to,length(to-from)-link.spring.rest,a.end.fixed && b.end.fixed);
            const auto hit=playerContact(previous,player,before,band,seconds);
            if (!hit.hit || (selected && walker.contact.fraction<=hit.fraction)) continue;
            walker.contact=hit;
            selected=&link;
        }
        if (!selected || !walking(f.player)) return;
        walker.pressure=0;
        walker.began=f.now-static_cast<unsigned>(elapsed*(1.f-walker.contact.fraction));
        if (walker.constrain(shape(*selected),travel,seconds)) {
            walker.serial=selected->serial;
            log("MAD | walking contact at %.2f m/s",walker.contact.speed);
        }
    }

    bool update(const melee::Frame& frame,bool visible,const End* aim=nullptr,bool cut=false,
                Entity direct={},const End* pin=nullptr,const View* current=nullptr,
                float depthLimit=std::numeric_limits<float>::infinity()) {
        trips.settle(frame);
        // The first click already reserves a person. Pending crossings of
        // another line must not trip them before the second click.
        pinnedPerson=pin && !pin->fixed && pin->body.kind==Kind::person ? pin->body.id : Entity{};
        canCut=false;
        strike=0;
        if (links.empty()) { walker={}; return false; }
        const auto origin=current ? current->player : ENTITY::GET_ENTITY_COORDS(frame.player,FALSE);
        if (!inWorld(origin)) { *this={}; return false; }
        const auto driver=PED::GET_VEHICLE_PED_IS_USING(frame.player,FALSE);
        const auto seconds=MISC::GET_FRAME_TIME();
        const float dt=std::isfinite(seconds) ? std::clamp(seconds,0.f,.08f) : 0.f;
        if (frame.held.valid()) {
            for (const auto& link : links) {
                auto& a=nodes[link.a];
                auto& b=nodes[link.b];
                if (a.end.body.id==frame.held) b.gripNeighbour=true;
                if (b.end.body.id==frame.held) a.gripNeighbour=true;
            }
        }
        for (auto& node : nodes) {
            node.update(frame.player,origin,frame.now,visible,frame.held);
            node.gripNeighbour=false;
        }
        const bool freshSample=!walker.ready || frame.now!=walker.sampled;
        walk(frame,origin,visible && dt>0 && !driver.valid());
        size_t showing=0;
        if (visible) {
            const auto view=current ? *current : camera(frame.player);
            visible=view.valid();
            mask=PlayerMask{view};
            if (visible) {
                // A fresh hit on a wall must block a cut behind it, even
                // while the cable's cached scene probes are catching up.
                if (aim && aim->fixed) depthLimit=std::min(depthLimit,view.depth(aim->point())+.15f);
                for (auto& link : links) {
                    const auto& a=nodes[link.a];
                    const auto& b=nodes[link.b];
                    if (!a.live || !b.live) continue;
                    if (link.impact.active() && !link.impact.sample(frame)) link.impact={};
                    link.projectCable(a,b,view,frame.now,&walker);
                    if (link.spans[0].visible() || (link.count==2 && link.spans[1].visible())) ++showing;
                }
                // In the local renderer the depth buffer tests the actual
                // silhouette, including moving limbs. Keep sight rays for
                // the portable fallback only.
                const bool depth=showing && batch.begin(view,depthSubmit());
                if (depth) for (auto& link : links) {
                    for (auto& span : link.spans) span.hidden=0;
                }
                for (size_t probes=0,visited=0;!depth && showing && probes<5 && visited<links.size()*5;++visited) {
                    if (sightCursor>=links.size()) sightCursor=0;
                    auto& link=links[sightCursor++];
                    const auto& a=nodes[link.a];
                    const auto& b=nodes[link.b];
                    if (a.live && b.live && link.probe(frame.player,view,a.end.body.id,b.end.body.id)) ++probes;
                }
            }
        }
        const float sun=showing ? daylight() : 1.f;
        const size_t selected=visible && aim ? underSight(*aim,depthLimit) : links.size();
        const bool remove=cut && selected<links.size();
        size_t kept=0;
        for (size_t i=0;i<links.size();++i) {
            auto& link=links[i];
            auto& a=nodes[link.a];
            auto& b=nodes[link.b];
            const bool winding=reelArmed && i==winch;
            if (remove && i==selected) {
                if (winding) stopReel();
                continue;
            }
            const bool simulate=a.ready && b.ready && dt>0;
            if (simulate && winding && reeling) link.spring.reel(dt);
            const auto span=b.end.point()-a.end.point();
            Vector3 impulse{};
            if (!a.live || !b.live ||
                !link.spring.step(span,b.velocity-a.velocity,simulate ? dt : 0.f,impulse)) {
                if (winding) stopReel();
                logLine(a.live && b.live ? "MAD | snapped" : "MAD | detached");
                continue;
            }
            const float wa=a.inverseMass(frame.held,driver), wb=b.inverseMass(frame.held,driver);
            if (wa+wb>0) {
                const auto pull=impulse*(2.f/(wa+wb));
                const auto first=pull*wa, second=pull*(-wb);
                // Both directions matter when the next link in a chain is a person.
                const auto reaction=[&](Node& person,const Node& peer,Vector3 tension,Vector3 recoil) {
                    if (person.end.body.kind!=Kind::person || peer.end.fixed) return recoil;
                    const float room=Spring::breakStretch+link.spring.rest-length(span);
                    return person.drag.tow(person.velocity,peer.velocity,tension,recoil,
                                           peer.end.body.car(),room,dt);
                };
                const auto onA=reaction(b,a,second,first);
                const auto onB=reaction(a,b,first,second);
                if (wa>0) a.push=a.push+onA;
                if (wb>0) b.push=b.push+onB;
            }
            if (link.impact.active()) resolve(link,frame,driver,origin);
            if (visible) {
                if (i==selected) canCut=true;
                const bool extending=pin && pin->valid() && !cut;
                const bool activeA=extending && pin->same(a.end);
                const bool activeB=extending && pin->same(b.end);
                for (int j=0;j<link.count;++j) {
                    const auto& span=link.spans[j];
                    if (!batch.add(span,sun,i==selected,activeA,activeB))
                        drawCable(span,link.stretch,mask,sun,i==selected,activeA,activeB,showing);
                }
            }
            if (winding) winch=kept;
            if (kept!=i) links[kept]=link;
            ++kept;
        }
        if (kept!=links.size()) {
            links.resize(kept);
            compact();
        }
        barriers(frame,driver,direct,origin);
        if (freshSample && walker.serial) {
            // A simultaneous cut, snap or vehicle hit cancels the nudge.
            const auto it=std::find_if(links.begin(),links.end(),
                [&](const Cable& link){ return link.serial==walker.serial; });
            if (it==links.end() || it->impact.active()) walker.serial=0;
            else if (length(walker.correction)>.0005f) {
                // Use the corrected position as the next input sample.
                if (nudge(frame.player,origin,walker.correction))
                    walker.previous=origin+walker.correction;
                else walker.serial=0;
            }
        }
        // Only one checked velocity write per body, even in a star or chain.
        for (auto& node : nodes) node.apply(dt,frame);
        return remove;
    }
};
}
