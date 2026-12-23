#pragma once
#include "couch_balance.h"
#include "couch_mining.h"
#include "log.h"
#include <cstdio>
#include <string>

namespace coop::balance {
// Active simulation steps, not elapsed wall time. No account IDs, paths,
// coordinates or inventory contents. Controlled by Measure Play in settings.
struct Sample {
    int steps=0,hits=0,meals=0,revives=0,falls=0,p1Hits=0,pickups=0;
    double xpBase=0,xpAward=0,damage=0,p1Damage=0;
    int rodAwards=0;
    double rodXp=0;
    int scaled[4]{},bossHits[4]{};
    double bossDamage[4]{};
    struct Member {
        int hits=0,meals=0,revives=0,falls=0,pickups=0;
        double damage=0;
    } bySeat[4]{};
};
struct Meter {
    Sample sample;
    Rules rules;
    int pace=0;
    bool running=false,joined=false;
    unsigned roster=0; // 0 is the original untagged one/two-player format.
    bool Present(int seat) const {
        return running && seat>=1 && seat<=4 &&
            ((roster?roster:joined?3u:1u)&(1u<<(seat-1)));
    }
    void Fall(int seat) {
        if(!Present(seat)) return;
        ++sample.falls;++sample.bySeat[seat-1].falls;
    }
    void Revive(int helper) {
        if(!Present(helper)) return;
        ++sample.revives;++sample.bySeat[helper-1].revives;
    }
    void Meal(int seat) {
        if(!Present(seat) || (!roster && seat!=2)) return;
        ++sample.meals;++sample.bySeat[seat-1].meals;
    }
    void Pickup(int seat) {
        if(!running) return;
        ++sample.pickups; // Includes callbacks without an identifiable collector.
        if(Present(seat)) ++sample.bySeat[seat-1].pickups;
    }
    std::string Participants() const {
        if(!roster) return {};
        std::string extra=" roster="+std::to_string(roster);
        for(int i=0;i<4;++i){
            if(!Present(i+1)) continue;
            const auto& seat=sample.bySeat[i];
            const auto prefix=" p"+std::to_string(i+1);
            // Existing columns already describe P1/P2 combat. Keep the
            // original hits/damage columns dedicated to P2 for old readers.
            if(i>=2) {
                char combat[800]{};
                std::snprintf(combat,sizeof combat,
                    " p%dHits=%d p%dDamage=%.4f p%dScaled=%d p%dBossHits=%d p%dBossDamage=%.4f",
                    i+1,seat.hits,i+1,seat.damage,i+1,sample.scaled[i],i+1,sample.bossHits[i],i+1,sample.bossDamage[i]);
                extra+=combat;
            }
            extra+=prefix+"Meals="+std::to_string(seat.meals)+prefix+"Pickups="+std::to_string(seat.pickups)+
                   prefix+"Falls="+std::to_string(seat.falls)+prefix+"Revives="+std::to_string(seat.revives);
        }
        return extra;
    }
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
                "rodAwards=%d rodXp=%.4f%s",
                joined?"coop":"solo",pace,preset==4?label:names[preset],s.steps,s.xpBase,
                s.xpAward,s.hits,s.damage,s.meals,s.revives,s.falls,s.p1Hits,s.p1Damage,s.pickups,
                s.scaled[0],s.scaled[1],s.bossHits[0],s.bossHits[1],s.bossDamage[0],s.bossDamage[1],
                s.rodAwards,s.rodXp,Participants().c_str());
        }
        sample={};
        running=false;
    }
    void Step(bool on,bool coop,int rate,Rules next,unsigned mask=0) {
        if(!coop) {rate=0;next={};}
        // Ignore transitional frames whose roster has not caught up with
        // game state. Never merge players who joined and left between steps.
        if(mask && (!(mask&1) || mask>15 || coop!=(mask!=1))) on=false;
        if(running && (!on || sample.steps>=3600 || coop!=joined || roster!=mask ||
                rate!=pace || !(rules==next))) Flush();
        if(!on) return;
        running=true;joined=coop;pace=rate;rules=next;roster=mask;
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
        if(!Present(seat)) return;
        const double dealt=before-(after>0?after:0.);
        ++sample.bySeat[seat-1].hits;
        sample.bySeat[seat-1].damage+=dealt;
        if(seat==1) { ++sample.p1Hits;sample.p1Damage+=dealt; }
        else if(seat==2) { ++sample.hits;sample.damage+=dealt; }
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
