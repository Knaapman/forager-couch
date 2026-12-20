#pragma once
#include "couch_balance.h"
#include "couch_mining.h"
#include "log.h"
#include <cstdio>

namespace coop::balance {
// Active simulation steps, not elapsed wall time. No account IDs, paths,
// coordinates or inventory contents. Opt in from settings on pad two.
struct Sample {
    int steps=0,hits=0,meals=0,revives=0,falls=0,p1Hits=0,pickups=0;
    double xpBase=0,xpAward=0,damage=0,p1Damage=0;
    int rodAwards=0;
    double rodXp=0;
    int scaled[2]{},bossHits[2]{};
    double bossDamage[2]{};
};
struct Meter {
    Sample sample;
    Rules rules;
    int pace=0;
    bool running=false,joined=false;
    void Flush() {
        const auto& s=sample;
        if(running && s.steps) {
            char label[48]{};
            const int preset=Preset(rules);
            if(preset==4) std::snprintf(label,sizeof label,"custom-%d-%d-%d-%d",
                rules.normal,rules.boss,rules.together,rules.rescue);
            Log("couch: stats mode=%s pace=%d preset=%s steps=%d xpBase=%.4f xpAward=%.4f "
                "hits=%d damage=%.4f meals=%d revives=%d falls=%d p1Hits=%d p1Damage=%.4f pickups=%d "
                "p1Scaled=%d p2Scaled=%d p1BossHits=%d p2BossHits=%d p1BossDamage=%.4f p2BossDamage=%.4f "
                "rodAwards=%d rodXp=%.4f",
                joined?"coop":"solo",pace,preset==4?label:names[preset],s.steps,s.xpBase,
                s.xpAward,s.hits,s.damage,s.meals,s.revives,s.falls,s.p1Hits,s.p1Damage,s.pickups,
                s.scaled[0],s.scaled[1],s.bossHits[0],s.bossHits[1],s.bossDamage[0],s.bossDamage[1],
                s.rodAwards,s.rodXp);
        }
        sample={};
        running=false;
    }
    void Step(bool on,bool coop,int rate,Rules next) {
        if(!coop) {rate=0;next={};}
        if(running && (!on || sample.steps>=3600 || coop!=joined ||
                rate!=pace || !(rules==next))) Flush();
        if(!on) return;
        running=true;joined=coop;pace=rate;rules=next;
        ++sample.steps;
    }
    void XP(double base,double award,bool mined=false) {
        if(!running || !(base>0) || award<0 || !std::isfinite(base) || !std::isfinite(award)) return;
        sample.xpBase+=base;
        sample.xpAward+=award;
        if(mined && base==award) {
            ++sample.rodAwards;
            sample.rodXp+=award;
        }
    }
    void Hit(int seat,int object,double before,double after,bool scaled) {
        if(!running || !std::isfinite(before) || !std::isfinite(after) || !(before>0 && before>after)) return;
        if(seat!=1 && !(seat==2 && joined)) return;
        const double dealt=before-(after>0?after:0.);
        if(seat==1) { ++sample.p1Hits;sample.p1Damage+=dealt; }
        else { ++sample.hits;sample.damage+=dealt; }
        if(scaled) ++sample.scaled[seat-1];
        if(Boss(object)) {
            ++sample.bossHits[seat-1];
            sample.bossDamage[seat-1]+=dealt;
        }
    }
};
inline Meter meter;
inline int hostId=0;
inline uint64_t generation=1;
inline bool ready=false;
inline void End() {
    if(mining::tags.enabled) mining::tags.Clear();
    if(hostId) ++generation;
    if(meter.running) meter.Flush();
    if(fight.enabled) fight.Clear();
    hostId=0;
}
inline void Applied(int seat,int id,int object,const void* instance,double before,double after,bool scaled=false) {
    fight.Hit(seat,id,object,instance,before,after);
    meter.Hit(seat,object,before,after,scaled);
}
} // namespace coop::balance
