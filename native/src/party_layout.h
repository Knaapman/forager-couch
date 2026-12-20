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
    int Count() const { return patterns[shape].count; }
    Rect Tile(int i) const { return patterns[shape].tile[i]; }
    bool operator==(const Plan& p) const {
        return shape==p.shape && std::equal(members,members+4,p.members);
    }
};
struct Cost {
    double pressure=0, score=0;
    int conflict=0;
};
struct Solver {
    Bounds group[16]{};
    Frame frame;
    int capacity;
    Plan best{};
    const Plan* anchors=nullptr;
    Cost cost{};
    bool found=false;
    Solver(const Frame& f,int available):frame(f),capacity(available) {
        for(unsigned m=1;m<16;++m)
            for(int i=0;i<4;++i) if(m&(1u<<i)) group[m].Add(frame.actor[i]);
    }
    Cost Rate(const Plan& p) const {
        Cost c;
        const auto& all=group[frame.active];
        const double extent=(std::max)({all.r-all.l,all.b-all.t,1.});
        for(int i=0;i<p.Count();++i) {
            const auto m=p.members[i];
            const auto& g=group[m];
            const Rect a=p.Tile(i);
            // Bound every member, not only the nearest link in a chain.
            const double dx=(g.r-g.l)/((std::min)(146.,frame.width*.6)*(.4+.6*a.w));
            const double dy=(g.b-g.t)/((std::min)(108.,frame.height*.51)*(.4+.6*a.h));
            c.pressure=(std::max)({c.pressure,dx,dy});
            if(g.count>1 && (frame.solo&m)) ++c.conflict;
            // Minimize within-group spread. Match the sign of the world
            // separation to the screen, giving pairs the wide arm of a T.
            const double x=2*(g.X()-all.X())/extent, y=2*(g.Y()-all.Y())/extent;
            c.score+=.25*(dx*dx+dy*dy)-(4*a.x+2*a.w-2)*x-(4*a.y+2*a.h-2)*y;
            if(g.count>1) c.score-=3.*(g.count-1)*a.w*a.h;
            // Keep intact parties on their edge through a subdivision or
            // partial reunion elsewhere. New parties follow world direction.
            if(anchors) for(int j=0;j<anchors->Count();++j) if(m==anchors->members[j]){
                const Rect old=anchors->Tile(j);
                const double overlapX=(std::min)(a.x+a.w,old.x+old.w)-(std::max)(a.x,old.x);
                const double overlapY=(std::min)(a.y+a.h,old.y+old.h)-(std::max)(a.y,old.y);
                if(overlapX<=0 || overlapY<=0) c.score+=32.;
                else if(a.x==old.x && a.y==old.y && a.w==old.w && a.h==old.h) c.score-=.25;
            }
        }
        return c;
    }
    void Consider(const Plan& p,double limit) {
        const auto next=Rate(p);
        if(found) {
            if(next.conflict!=cost.conflict) {
                if(next.conflict>cost.conflict) return;
            } else if((next.pressure<=limit)!=(cost.pressure<=limit)) {
                if(next.pressure>limit) return;
            } else if(next.pressure>limit && std::abs(next.pressure-cost.pressure)>.001) {
                if(next.pressure>cost.pressure) return;
            } else if(best.Count()!=p.Count()) {
                if(p.Count()>best.Count()) return;
            } else if(next.score>=cost.score-1.e-6) return;
        }
        best=p;cost=next;found=true;
    }
    // At most 223 ordered placements. Fixed depth, no per-frame heap use.
    void Assign(Plan& p,int i,unsigned remaining,double limit) {
        if(i+1==p.Count()) {
            p.members[i]=remaining;
            Consider(p,limit);
            return;
        }
        for(unsigned m=1;m<remaining;++m) if((m&remaining)==m) {
            if(group[remaining^m].count<p.Count()-i-1) continue;
            p.members[i]=m;
            Assign(p,i+1,remaining^m,limit);
        }
    }
    void Solve(double limit) {
        found=false;
        for(int i=0;i<8;++i) {
            Plan p{i,{}};
            if(p.Count()>capacity || p.Count()>group[frame.active].count) break;
            Assign(p,0,frame.active,limit);
            if(found && !cost.conflict && cost.pressure<=limit && best.Count()<p.Count()) break;
        }
    }
};
struct Tracker {
    Plan current{},pending{};
    int age=0;
    unsigned active=0,solo=0;
    Plan Update(Solver& s) {
        const auto& f=s.frame;
        const bool changed=active!=f.active || current.Count()>s.capacity;
        if(!changed && current.Count()>1) s.anchors=&current;
        s.Solve(1.);
        active=f.active;solo=f.solo;
        const auto prior=changed?Cost{}:s.Rate(current);
        // A held crossing is not a request to trade screen positions.
        // Screen sides unlock only when those groups fit a merged view.
        if(!changed && !prior.conflict && prior.pressure<=1. && s.best.Count()==current.Count()){
            age=0;
            return current;
        }
        if(changed || prior.conflict>s.cost.conflict ||
           (prior.pressure>1. && (s.cost.pressure<=1. || prior.pressure>s.cost.pressure+.12))) {
            age=0; return current=s.best;
        }
        // Merges must settle first, and a pair near the edge
        // should be well inside before merging. Never reassign seats.
        if(s.best.Count()<current.Count() && s.cost.pressure>.76) s.Solve(.76);
        if(current==s.best || s.best.Count()>current.Count() ||
           (s.best.Count()==current.Count() && s.cost.score+.32>=prior.score)) {
            age=0;return current;
        }
        if(!(s.best==pending)) { pending=s.best;age=0; }
        if(++age>=(s.best.Count()<current.Count()?18:12)) { age=0;current=pending; }
        return current;
    }
};
}
