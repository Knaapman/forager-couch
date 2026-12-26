#pragma once
#include "phone_transport.h"
#include "couch_companion.h"
#include <algorithm>
#include <map>

namespace coop::phone {
// Built on the exporter worker using copied metadata. No client-supplied
// picture indices or arbitrary item lookups reach the game drawing routines.
template<class Frame>
void MenuPage(Page& page,const Query& q,int seat,const Frame& data) {
    const auto number=[](double n){return std::to_string(static_cast<long long>(n));};
    const auto percent=[](double have,double need) {
        return need>0?int(std::clamp(100.*have/need,0.,100.)):-1;
    };
    const auto stock=[&](int id){
        const auto i=std::find_if(data.items.begin(),data.items.end(),[&](const Item& i){return i.item==id;});
        return i==data.items.end()?0:i->count;
    };
    const int first=q.page*perPage;
    const auto add=[&](Row r){
        const int index=page.total++;
        if(index>=first && index<first+perPage) page.rows.push_back(std::move(r));
    };
    for(const auto& actor:data.players) if(actor.seat==seat) page.tint=actor.color;
    const auto& journal=data.journal;
    switch(q.menu) {
    case Bag:
        page.title="backpack";page.caption="shared inventory";page.empty="backpack is empty";
        for(const auto& it:data.items) {
            add({it.item,it.name,number(it.count),"total "+number(it.count),{},it.value});
        }
        break;
    case Craft:case Build: {
        const bool craft=q.menu==Craft;
        page.title=craft?"craft":"build";
        page.caption=craft?"station recipes":"blueprints";
        page.empty=craft?"open a station with lt + a":"open build on tv";
        for(const auto& r:craft?data.recipes:data.buildings) {
            Row row{craft?r.item:-1,r.name,{},r.station};
            std::map<int,int> costs;
            for(auto [id,n]:r.needs) costs[id]+=n;
            bool ready=true;
            for(auto [id,n]:costs) {
                const auto total=r.stock.find(id);
                const int have=craft && total!=r.stock.end()?total->second:stock(id);
                const auto label=data.names.find(id);
                row.parts.push_back({id,have,n,label==data.names.end()?"material":label->second});
                if(have<n) ready=false;
            }
            row.badge=craft && !r.stations[seat]?"view":ready?"ready":"need";
            if(!craft) {
                row.sprite=r.sprite;row.w=r.width;row.h=r.height;
                row.footer="place on tv";
            } else row.footer=!r.stations[seat]?"check your station on tv":
                ready?"one craft":"check materials";
            add(std::move(row));
        }
        break;
    }
    case Skills:
        page.title="skills";page.caption=number(data.points)+" points";page.empty="no revealed skills";
        for(auto [id,learned]:journal.skills) {
            const auto text=companion::SkillText(id);
            if(text.first.empty()) continue;
            Row row{-1,text.first,learned?"yes":"","skill",text.second,learned?"learned":"learn on tv"};
            row.sprite=1261;row.sub=id;row.w=row.h=32;
            add(std::move(row));
        }
        break;
    case Gear:
        page.title="gear";page.caption="equipment";page.empty="no gear found";
        for(const auto& slot:journal.gear)
            add({slot.first,slot.second,{},"gear",{},"discovered"});
        break;
    case Feats:
        page.title="feats";page.caption="shared progress";page.empty="no feats available";
        for(const auto& entry:journal.feats) {
            const auto text=companion::FeatText(entry.id);
            if(text.second.empty()) continue;
            Row row{-1,entry.completed?text.first:"????",number(entry.percent)+"%",
                entry.completed?"completed":"progress",text.second,number(entry.percent)+" / 100"};
            row.sprite=entry.completed?1264:1265;row.sub=entry.id;row.w=row.h=64;
            row.progress=entry.percent;
            add(std::move(row));
        }
        break;
    case Team:
        page.title="party";page.caption="level "+number(data.level);
        for(const auto& actor:data.players) {
            Row row{-1,"player "+number(actor.seat),"p"+number(actor.seat),
                actor.seat==seat?"you":"party",
                "hearts "+number(actor.hp)+" / "+number(actor.maxHp)+"\nstamina "+
                number(actor.energy)+" / "+number(actor.maxEnergy),
                actor.rescueSeconds?"rescue "+number(actor.rescueSeconds)+"s":
                actor.frozen?"frozen":actor.potions.empty()?"active":actor.potions.front()};
            row.sprite=1269;row.sub=actor.hp>0?0:1;row.w=row.h=36;
            row.progress=percent(actor.hp,actor.maxHp);
            row.stamina=percent(actor.energy,actor.maxEnergy);
            add(std::move(row));
        }
        break;
    case Goals: {
        page.title="shopping list";page.caption="available / needed";page.empty="pin recipes or buildings";
        page.total=first;
        for(auto [id,need]:q.goals) {
            int have=0;
            std::string name;
            for(const auto& it:data.items) if(it.item==id) {have=it.count;name=it.name;break;}
            for(const auto& recipe:data.recipes) {
                const auto total=recipe.stock.find(id);
                if(total!=recipe.stock.end()) {have=total->second;break;}
            }
            const auto info=data.names.find(id);
            if(info!=data.names.end()) name=info->second;
            // Only IDs recognized by the game in this session may draw a sprite.
            Row row{name.empty()?-1:id,name.empty()?"material "+number(id):name,number(have)+"/"+number(need),
                 have>=need?"ready":"need "+number(need-have),"available "+number(have)+"\nneeded "+number(need),
                 "includes last seen costs"};
            row.progress=percent(have,need);
            add(std::move(row));
        }
        break;
    }
    case More:
        page.title="more";page.caption="choose a menu";
        for(const Row& r:std::vector<Row>{
            {88,"party","party","vitals","health and stamina"},
            {110,"shopping list","list","materials","totals for pinned goals"},
            {6,"requests","asks","islanders","known requests"},
            {25,"vault","vault","storage","visit a vault"},
            {111,"market","shop","trade","visit a market"},
            {0,"land","land","islands","check land on tv"},
            {121,"gear","gear","gear","tools and equipment"},
            {31,"feats","feats","feats","shared progress"},
            {139,"settings","setup","phone","display and connection"}}) add(r);
        break;
    case Settings:
        page.title="settings";page.caption="player "+number(seat);
        add({110,"preferences","options","display","connection and history"});
        add({6,"clear pins","clear","on this phone","clear pins and history"});
        add({112,"unpair","leave","connection","disconnect this phone"});
        break;
    default: {
        const auto& rows=q.menu==Requests?journal.requests:q.menu==Vault?journal.vault:
                         q.menu==Market?journal.market:journal.lands;
        page.title=q.menu==Requests?"requests":q.menu==Vault?"vault":q.menu==Market?"market":"land";
        page.caption=q.menu==Requests?"known requests":"player "+number(seat);
        page.empty=q.menu==Requests?"no known requests":"open "+page.title+" on tv";
        for(const auto& r:rows) if(!r.seat || r.seat==seat) {
            Row row{r.item,r.name,r.badge,page.title,r.description,"continue on tv"};
            if(q.menu==Requests) row.description+="\nin bag "+number(stock(r.item));
            add(std::move(row));
        }
        break;
    }
    }
}
} // namespace coop::phone
