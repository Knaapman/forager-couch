#pragma once
#include <cmath>
#include <cstdint>

// Combat settings never change the vanilla HP pool, save or native death
// threshold. Percentages describe the extra direct-hit work at full uptime.
namespace coop::balance {
struct Rules {
    int normal=0, boss=0, together=1, rescue=12;
    bool Valid() const {
        return normal>=0 && normal<=100 && normal%25==0 &&
               boss>=0 && boss<=100 && boss%25==0 &&
               (together==0 || together==1) && (rescue==9 || rescue==12 || rescue==18);
    }
    bool operator==(const Rules& other) const {
        return normal==other.normal && boss==other.boss &&
               together==other.together && rescue==other.rescue;
    }
};
constexpr Rules presets[]={{},{0,0,1,18},{0,50,1,12},{25,75,1,12}};
constexpr const char* names[]={"original","casual","balanced","challenging","custom"};
inline int Preset(const Rules& r) {
    for(int i=0;i<4;i++) if(r==presets[i]) return i;
    return 4;
}
inline bool Boss(int object) {
    return object==27 || object==45 || object==32 || object==34 ||
           object==36 || object==41 || object==42;
}

// Track actual hits, never inputs, whiffs or immune phases. If a cache slot
// is reused we prefer one full-strength hit over carrying pressure between foes.
struct Fight {
    struct Target {
        int id=0, kind=0;
        const void* instance=nullptr;
        uint64_t by[4]{};
        double dealt[4]{};
    };
    Target targets[128]{};
    uint64_t now=0;
    int room=-1;
    Rules rules{};
    bool enabled=false;
    void Begin(const Rules& next,int where,bool both) {
        const bool active=both && next.Valid() && (next.normal || next.boss);
        if(enabled && (!active || !(rules==next) || where!=room)) Clear();
        enabled=active;
        rules=next;
        room=where;
        ++now;
    }
    void Clear() { *this={}; }
    static int Partner(const Target& t,int seat) {
        // Only the most recent unspent contribution can affect the next
        // hit. A solo combo never consumes its own damage as a team hit.
        int partner=-1;
        for(int i=0;i<4;++i) if(i!=seat-1 && t.dealt[i]>0 &&
            (partner<0 || t.by[i]>t.by[partner])) partner=i;
        return partner;
    }
    int Extra(int seat,int id,int object,const void* instance) const {
        if(!enabled || !instance || id<=0 || object<=0 || (seat<1 || seat>4)) return 0;
        const auto& t=targets[id%128];
        if(rules.together) {
            if(t.id!=id || t.kind!=object || t.instance!=instance) return 0;
            const auto other=Partner(t,seat);
            if(other<0 || !t.by[other] || now-t.by[other]>180) return 0;
        }
        return Boss(object)?rules.boss:rules.normal;
    }
    // A single weak partner hit must not penalize a rapid string of strong
    // attacks. Spend at most one matching hit, capped by actual HP lost.
    double Amount(double base,int seat,int id,int object,const void* instance) const {
        const int extra=Extra(seat,id,object,instance);
        if(!extra || !(base>0) || !std::isfinite(base)) return base;
        const double ratio=extra/100.;
        const double scaled=base/(1.+ratio);
        if(!rules.together) return scaled;
        const auto& t=targets[id%128];
        const double floor=base-t.dealt[Partner(t,seat)]*ratio;
        return floor>scaled?floor:scaled;
    }
    void Hit(int seat,int id,int object,const void* instance,double before,double after) {
        if(!enabled || !rules.together || !instance || id<=0 || object<=0 || (seat<1 || seat>4) ||
           !std::isfinite(before) || !std::isfinite(after) || !(before>after)) return;
        auto& t=targets[id%128];
        const bool same=t.id==id && t.kind==object && t.instance==instance;
        if(after<=0) { if(same) t={}; return; }
        if(!(Boss(object)?rules.boss:rules.normal)) return;
        if(!same) t={id,object,instance};
        if(auto partner=Partner(t,seat);partner>=0) t.dealt[partner]=0;
        t.dealt[seat-1]=before-after;
        t.by[seat-1]=now;
    }
};
inline Fight fight;
} // namespace coop::balance
