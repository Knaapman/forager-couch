#pragma once
#include <algorithm>
#include <cmath>

// Pure geometry. Seat bits identify people, independent of controller ports,
// camera ids and the order in which the game draws its views.
namespace coop::spatial {
struct Rect { double x=0,y=0,w=1,h=1; };
struct Position { double x=0,y=0; };
struct Frame {
    unsigned active=0, solo=0;
    Position actor[4]{};
    double width=320,height=180;
    double seconds=1./60.;
    double (*pressure)(unsigned mask,Rect tile,void* context)=nullptr;
    void* context=nullptr;
    unsigned readers=0;
    bool combat=false;
};
struct Bounds {
    double l=0,r=0,t=0,b=0;
    int count=0;
    double X() const { return (l+r)*.5; }
    double Y() const { return (t+b)*.5; }
    void Add(Position p) {
        if(!count++) { l=r=p.x;t=b=p.y;return; }
        l=(std::min)(l,p.x); r=(std::max)(r,p.x);
        t=(std::min)(t,p.y); b=(std::max)(b,p.y);
    }
};
struct Pattern { int count; Rect tile[4]; };
constexpr Rect TL{0,0,.5,.5}, TR{.5,0,.5,.5}, BL{0,.5,.5,.5}, BR{.5,.5,.5,.5};
constexpr Rect left{0,0,.5,1},right{.5,0,.5,1},top{0,0,1,.5},bottom{0,.5,1,.5};
constexpr Pattern patterns[]={
    {1,{{}}}, {2,{left,right}}, {2,{top,bottom}},
    {3,{TL,TR,bottom}}, {3,{top,BL,BR}}, {3,{TL,BL,right}}, {3,{left,TR,BR}},
    {4,{TL,TR,BL,BR}}
};
struct Plan {
    int shape=0;
    unsigned members[4]{};
    // First pane in tenths. Shape numbers stay compatible with the
    // renderer. Only a three-person group opposite a single gets 60%.
    int first=5;
    // For a temporary T, remember the previous two-way cut even if
    // a reward takes over the screen. This does not change the tiles.
    int previousAxis=0;
    int Count() const { return patterns[shape].count; }
    Rect Tile(int i) const {
        if(first==5 || Count()!=2) return patterns[shape].tile[i];
        const double cut=first/10.;
        if(shape==1) return i==0?Rect{0,0,cut,1}:Rect{cut,0,1-cut,1};
        return i==0?Rect{0,0,1,cut}:Rect{0,cut,1,1-cut};
    }
    bool operator==(const Plan& p) const {
        return shape==p.shape && first==p.first && std::equal(members,members+4,p.members);
    }
};
struct Cost {
    double pressure=0, score=0, distance=0, merging=0, panel=0;
    int conflict=0, shiftedReaders=0;
    bool Fits(double limit) const {return pressure<=1. && merging<=limit;}
};
struct Solver {
    Bounds group[16]{};
    Frame frame;
    int capacity;
    Plan best{};
    const Plan* anchors=nullptr;
    bool rosterChange=false;
    Cost cost{};
    bool found=false,lockOrientation=false,actorBounds=false,protectReaderReunions=true;
    // The same partial group in one of 17 rectangles occurs repeatedly.
    // Avoid re-running the caller's GUI and cursor geometry for every plan.
    mutable double checks[17][16]{};
    mutable unsigned checked[17]{};
    Solver(const Frame& f,int available):frame(f),capacity(available) {
        for(unsigned m=1;m<16;++m)
            for(int i=0;i<4;++i) if(m&(1u<<i)) group[m].Add(frame.actor[i]);
    }
    double Panel(unsigned m,Rect a) const {
        if(!frame.pressure) return 0.;
        int index=0;
        if(a.h<1 && a.w<1) index=1+int(a.x>0)+2*int(a.y>0);
        else if(a.h<1 || a.w<1) {
            const double length=a.w<1?a.w:a.h;
            index=(a.w<1?5:11)+3*int(a.x+a.y>0)+(length<.5?0:length>.5?2:1);
        }
        auto& value=checks[index][m];
        if(!(checked[index]&(1u<<m))) {
            checked[index]|=1u<<m;
            const double n=frame.pressure(m,a,frame.context);
            value=std::isfinite(n)?(std::max)(0.,n):1.e9;
        }
        return value;
    }
    int Cut(const Plan& p) const {
        if(p.Count()!=2 || group[frame.active].count!=4) return 5;
        // Don't make a short row or narrow column unusable. The choice
        // depends on the base view, never on a lens's current zoom.
        if(p.shape==1 ? frame.width<300 : frame.height<240) return 5;
        const int n=group[p.members[0]].count;
        return n==3?6:n==1?4:5;
    }
    Position Span(Rect a) const {
        return {(std::min)(146.,frame.width*.6)*(.4+.6*a.w),
                (std::min)(108.,frame.height*.51)*(.4+.6*a.h)};
    }
    int ShiftedReaders(const Plan& p) const {
        if(!anchors || !frame.readers) return 0;
        int shifted=0;
        for(int i=0;i<anchors->Count();++i) {
            const unsigned readers=anchors->members[i]&frame.readers;
            if(!readers) continue;
            const auto prior=anchors->Tile(i);
            unsigned still=0;
            for(int j=0;j<p.Count();++j) {
                const auto next=p.Tile(j);
                // Menu docking also depends on which players share the
                // view. Retiling the same rectangle with a different
                // group can move the menu to the opposite edge.
                if(p.members[j]==anchors->members[i] &&
                   next.x==prior.x && next.y==prior.y && next.w==prior.w && next.h==prior.h)
                    still|=p.members[j];
            }
            shifted+=group[readers&~still].count;
        }
        return shifted;
    }
    Cost Rate(const Plan& p) const {
        Cost c;
        const auto& all=group[frame.active];
        const double extent=(std::max)({all.r-all.l,all.b-all.t,1.});
        for(int i=0;i<p.Count();++i) {
            const auto m=p.members[i];
            const auto& g=group[m];
            const Rect a=p.Tile(i);
            const auto span=Span(a);
            const double dx=(g.r-g.l)/span.x,dy=(g.b-g.t)/span.y;
            c.distance=(std::max)({c.distance,dx,dy});
            c.panel=(std::max)(c.panel,Panel(m,a));
            if(g.count>1 && (frame.solo&m)) ++c.conflict;
            // Minimize within-group spread. Match the sign of the world
            // separation to the screen, giving pairs the wide arm of a T.
            const double x=2*(g.X()-all.X())/extent, y=2*(g.Y()-all.Y())/extent;
            c.score+=.25*(dx*dx+dy*dy)-(4*a.x+2*a.w-2)*x-(4*a.y+2*a.h-2)*y;
            if(g.count>1) c.score-=6.*(g.count-1)*a.w*a.h;
            // Charge for moving *people*, not only identical groups.
            // A child cut from its old pane retains full overlap. A party
            // losing a member should keep everyone else on their edges.
            bool intact=false;
            int previousGroups=0;
            if(anchors) for(int j=0;j<anchors->Count();++j) {
                const auto before=anchors->members[j];
                const int common=group[m&before].count;
                if(!common) continue;
                ++previousGroups;
                intact|=m==before;
                const Rect old=anchors->Tile(j);
                const double overlapX=(std::min)(a.x+a.w,old.x+old.w)-(std::max)(a.x,old.x);
                const double overlapY=(std::min)(a.y+a.h,old.y+old.h)-(std::max)(a.y,old.y);
                const double overlap=(std::max)(0.,overlapX)*(std::max)(0.,overlapY);
                const double loss=1.-overlap/(std::min)(a.w*a.h,old.w*old.h);
                c.score+=loss*(2.2*common+(m==before?6.:0.));
                // If a reader has to subdivide, prefer the child nearest
                // their former dock over moving them across a whole seam.
                // Full overlap leaves ordinary directional splits intact.
                if(frame.readers) c.score+=loss*5.*group[m&before&frame.readers].count;
                // A visitor can cross from one arm of a T to the long
                // pane. Expand that pane on its original side instead of
                // moving the two stationary groups to a different axis.
                if(anchors->Count()==2 && p.Count()==3 &&
                   ((old.w==1 && a.h==1) || (old.h==1 && a.w==1)))
                    c.score+=9.;
                // A scout leaving camp to catch up with the other party
                // should get the half they are walking toward. Otherwise
                // their camera must cross the whole divider at reunion.
                if(anchors->Count()==2 && p.Count()==3 && g.count==1 &&
                   group[before].count>=2 && a.w<1. && a.h<1.) {
                    const auto& camp=group[before^m];
                    const auto& other=group[anchors->members[1-j]];
                    const bool column=anchors->shape==1;
                    const double sign=(column?old.x:old.y)>0?-1.:1.;
                    const double progress=sign*(column?g.X()-camp.X():g.Y()-camp.Y());
                    const double remaining=sign*(column?other.X()-g.X():other.Y()-g.Y());
                    const double cross=column?g.Y()-camp.Y():g.X()-camp.X();
                    if((column?a.x:a.y)==(sign>0?.5:0.) && progress>32. &&
                       progress>std::abs(cross)*1.25 && remaining>=0.) c.score-=4.;
                }
                if(m==before && a.x==old.x && a.y==old.y && a.w==old.w && a.h==old.h)
                    c.score-=.25;
            }
            // An unchanged group near the outer edge must not prevent a
            // separate, tightly clustered pair from reuniting.
            if(!intact && (!rosterChange || previousGroups>1)) c.merging=(std::max)({c.merging,dx,dy});
        }
        // Preserve the original dividing line through a temporary third
        // pane. A T formed from a four-way grid has no preferred axis.
        if(anchors && anchors->previousAxis && p.Count()==2 && p.shape!=anchors->previousAxis) c.score+=9.;
        c.pressure=(std::max)(c.distance,c.panel);
        c.shiftedReaders=ShiftedReaders(p);
        return c;
    }
    void Consider(const Plan& p,double limit) {
        // A growing gap inside one group is not a request to rotate
        // everybody else. Subdivide that group before turning a stationary
        // player's column into a row or moving them to the opposite corner.
        if(lockOrientation && anchors && p.Count()==anchors->Count() &&
           (p.shape!=anchors->shape || !std::equal(p.members,p.members+p.Count(),anchors->members)) &&
           std::is_permutation(p.members,p.members+p.Count(),anchors->members)) return;
        const auto next=Rate(p);
        // Wait for the reader to close their menu before a reunion takes
        // their dock with it. Other panes can still reunite on their side.
        // Solve can retry without this guard when the old roster no longer
        // has enough players or cameras for its old pane arrangement.
        if(protectReaderReunions && anchors && p.Count()<anchors->Count() && next.shiftedReaders) return;
        if(found) {
            if(next.conflict!=cost.conflict) {
                if(next.conflict>cost.conflict) return;
            } else if((next.panel<=1.)!=(cost.panel<=1.)) {
                if(next.panel>1.) return;
            } else if(next.panel>1. && std::abs(next.panel-cost.panel)>1.e-6) {
                if(next.panel>cost.panel) return;
            } else if(next.Fits(limit)!=cost.Fits(limit)) {
                if(!next.Fits(limit)) return;
            } else if(!next.Fits(limit) && std::abs(next.pressure-cost.pressure)>.001) {
                if(next.pressure>cost.pressure) return;
            } else if(next.shiftedReaders!=cost.shiftedReaders) {
                if(next.shiftedReaders>cost.shiftedReaders) return;
            } else if(best.Count()!=p.Count()) {
                if(p.Count()>best.Count()) return;
            } else if(next.score>=cost.score-1.e-6) return;
        }
        best=p;cost=next;found=true;
    }
    // Fixed depth, no per-frame heap use. Evaluate equal halves as a
    // fallback if the wider triple would clip the other seat's panel.
    void Assign(Plan& p,int i,unsigned remaining,double limit) {
        if(i+1==p.Count()) {
            p.members[i]=remaining;
            p.first=Cut(p);
            if(p.first!=5 && (Panel(p.members[0],p.Tile(0))>1. || Panel(p.members[1],p.Tile(1))>1.)) {
                Plan halves=p;
                halves.first=5;
                Consider(halves,limit);
            }
            Consider(p,limit);
            return;
        }
        for(unsigned m=1;m<remaining;++m) if((m&remaining)==m) {
            if(group[remaining^m].count<p.Count()-i-1) continue;
            p.members[i]=m;
            Assign(p,i+1,remaining^m,limit);
        }
    }
    void Solve(double limit,int maxPanes=4) {
        found=false;
        for(int i=0;i<8;++i) {
            Plan p{i,{}};
            if(p.Count()>capacity || p.Count()>maxPanes || p.Count()>group[frame.active].count ||
               (found && !cost.conflict && cost.Fits(limit) && best.Count()<p.Count())) break;
            Assign(p,0,frame.active,limit);
        }
    }
};
struct Tracker {
    Plan current{},pending{};
    double age=0,together=0;
    unsigned active=0,solo=0;
    Position last[4]{},speed[4]{};
    bool sampled=false;
    int preferredCut=5;
    void Resume(const Plan& plan,unsigned mask) {
        *this={};
        current=plan;active=mask;preferredCut=plan.first;
    }
    void Motion(const Frame& f,double dt) {
        const double response=1.-std::exp(-dt/.06);
        for(int i=0;i<4;++i) {
            const Position p=f.actor[i];
            auto& v=speed[i];
            const double dx=p.x-last[i].x,dy=p.y-last[i].y;
            // A teleport or a new connection has no reliable velocity.
            if(!sampled || !(active&f.active&(1u<<i)) || dx*dx+dy*dy>900.*900.*dt*dt)
                v={};
            else {
                v.x+=response*(dx/dt-v.x);
                v.y+=response*(dy/dt-v.y);
            }
            last[i]=p;
        }
        sampled=true;
    }
    bool Reunion(const Solver& s,const Plan& before,const Plan& after,bool& movingTogether) const {
        movingTogether=true;
        for(int i=0;i<after.Count();++i) {
            const auto mask=after.members[i];
            if(s.group[mask].count<2 ||
               std::find(before.members,before.members+before.Count(),mask)!=before.members+before.Count())
                continue;
            Bounds forecast,velocities;
            for(int j=0;j<4;++j) if(mask&(1u<<j)) {
                const auto v=speed[j],p=s.frame.actor[j];
                velocities.Add(v);
                forecast.Add({p.x+.35*v.x,p.y+.35*v.y});
            }
            const auto span=s.Span(after.Tile(i));
            if(forecast.r-forecast.l>span.x*.95 || forecast.b-forecast.t>span.y*.95) return false;
            if(velocities.r-velocities.l>span.x*.30 || velocities.b-velocities.t>span.y*.30)
                movingTogether=false;
        }
        return true;
    }
    // Every reduction in pane count must put at least two people from
    // different panes together. Even the full screen cannot fit a pair
    // outside this bound. Check the six possible pairs before measuring
    // alternate HUD layouts for four explorers on distant islands.
    bool CanMeet(const Solver& s,double limit) const {
        const auto span=s.Span({});
        for(int i=0;i<4;++i) {
            const unsigned bit=1u<<i;
            if(!(s.frame.active&bit) || (s.frame.solo&bit)) continue;
            unsigned across=s.frame.active&~s.frame.solo;
            for(int k=0;k<current.Count();++k)
                if(current.members[k]&bit) across&=~current.members[k];
            for(int j=i+1;j<4;++j) if(across&(1u<<j)) {
                const auto& g=s.group[bit|(1u<<j)];
                if((g.r-g.l)/span.x<=limit && (g.b-g.t)/span.y<=limit) return true;
            }
        }
        return false;
    }
    Plan Update(Solver& s) {
        const auto& f=s.frame;
        const double dt=f.seconds>0 && std::isfinite(f.seconds)?(std::min)(f.seconds,.10):1./60.;
        const bool resumed=active && !sampled;
        Motion(f,dt);
        const bool changed=active!=f.active || current.Count()>s.capacity;
        if(active && current.Count()>1) s.anchors=&current;
        active=f.active;solo=f.solo;
        auto keep=[&]{age=together=0.;return current;};
        auto commit=[&]{
            if(s.best.Count()==3)
                s.best.previousAxis=current.Count()==2?current.shape:current.previousAxis;
            current=s.best;preferredCut=s.Cut(current);return keep();
        };
        if(changed) {
            // A controller change must update membership immediately, but
            // shouldn't briefly collapse separated groups near a split.
            // New seats alone can still share any pane that fits.
            s.rosterChange=true;
            s.Solve(.76);
            if(!s.found) {
                s.protectReaderReunions=false;
                s.Solve(1.);
            }
            return commit();
        }
        // Re-evaluate the divider only when a base dimension crosses
        // its size threshold. A moving cursor that needed equal halves
        // should not oscillate the seam every time it touches an edge.
        const int cut=s.Cut(current);
        if(cut!=preferredCut) {
            auto resized=current;
            resized.first=cut;
            if(!s.ShiftedReaders(resized)) {
                preferredCut=cut;
                if(cut==5 || s.Rate(resized).panel<=1.) current=resized;
            }
        }
        const auto prior=s.Rate(current);
        if(resumed && prior.pressure>1.) {
            s.Solve(1.);
            return s.found?commit():keep();
        }
        const bool safe=!prior.conflict && prior.pressure<=1.;
        if(safe && current.Count()==1) {s.best=current;s.cost=prior;s.found=true;return keep();}
        // A safe layout can only merge. Skip the more expensive
        // permutations of the same or a larger number of panes.
        s.lockOrientation=(prior.panel<=1. || s.actorBounds) && current.Count()<s.capacity;
        if(safe && !CanMeet(s,.76)) return keep();
        if(safe) s.Solve(.76,current.Count()-1);
        else s.Solve(1.);
        if(!s.found || s.best==current) return keep();
        // When every available layout exceeds a target (e.g. a distant
        // cursor), tiny changes of angle must not rotate the entire screen.
        if(prior.panel>1. && s.cost.panel>1. && prior.conflict==s.cost.conflict &&
           s.cost.panel+.05>=prior.panel && s.cost.distance+.10>=prior.distance)
            return keep();
        if(prior.conflict>s.cost.conflict || (prior.panel>1. && (s.cost.panel<=1. || s.cost.panel+.05<prior.panel)))
            return commit();
        const bool merge=s.best.Count()<current.Count();
        const bool handoff=s.best.Count()==current.Count();
        if(!safe && prior.distance>1.12 && s.cost.distance<prior.distance-.001) return commit();
        if(!merge) {
            // Moving across an established divide is not permission to
            // exchange sides. Allow small overloads during a brief detour.
            if(safe || (handoff && prior.distance<=1.08 && s.cost.distance+.06>=prior.distance))
                return keep();
        } else if(!s.cost.Fits(.76) || s.cost.conflict) return keep();
        bool travelling=false;
        if(merge && !Reunion(s,current,s.best,travelling)) return keep();
        if(!(pending==s.best)) {pending=s.best;age=together=0.;}
        age+=dt;
        together=travelling?together+dt:0.;
        // A step past the boundary while harvesting should not buy a
        // whole split/reunion cycle. Fade the extra grace out as the gap
        // grows. Combat, unsafe panel geometry and hard splits stay fast.
        const double grace=f.combat?.10:.10+std::clamp(1.10-prior.distance,0.,.08);
        if(merge ? age+1.e-9>=.65 || together+1.e-9>=.35 :
                   age+1.e-9>=(handoff?.18:grace)) return commit();
        return current;
    }
};
}
