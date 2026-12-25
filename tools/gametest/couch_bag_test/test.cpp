#define COUCH_HOLD_FIXTURE
// Standalone host doubles around the production bag code. Never enter a GML runtime.
#include "yyc.h"
#include "couch.h"
#include "couch_input.h"
#include "couch_items.h"
#include "couch_place.h"
#include "couch_land.h"
#include "puppet.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
bool ReadyForCollection(yyc::CInstance*);
void AgeOffer();
bool CurrentAnimal(yyc::CInstance*,yyc::CInstance*,int);

#define CHECK(expr) do { if (!(expr)) { \
    std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr); std::exit(1); \
} } while(false)

namespace fake {
yyc::ScriptFn summon=nullptr;
bool bossActive=false;
struct Stack { int id=-4, amount=0; };
std::array<Stack,40> grid;
bool available=true, rejectRemoval=false;
double hostHp=3,hostMax=3,hostEnergy=100,hostLimit=100;
double mealHp=1,mealEnergy=30;
int mealXp=0;
bool invalidMeal=false;
bool nestedFairy=false;
#ifdef COUCH_FOUR
int rejoinDuringDebit=0,absentSeat=0;
bool aidActors=false;
// Enabled only by the four-seat parity fixture. IDs match the size of
// Steam 4.1.9's English item-name catalog. Labels, sprites and prices are
// synthetic so an off-by-one read cannot look like the expected item.
constexpr int menuItems=319;
bool menuSurvey=false;
bool noPrice=false;
int menuSeat=1,requestItem=0;
double npcY=0.;
std::vector<std::pair<int,int>> drawnIcons;
std::vector<std::string> drawnLines;
#endif
bool namedEnergy=true;
bool directEnergy=false;
int selected=0;
int points=2,skillCount=64,purchases=0;
int skillCalls=0,skillOwner=0;
bool rejectSkill=false,missingSkills=false;
std::array<int,64> tree{};
std::vector<int> equipment;
std::array<int,103> featUnlocked{},featProgress{};
int featNameReads=0;
std::array<int,4> toolbar{114,121,126,-4};
int height=2, dirty=0, callbacks=0, labels=0, debits=0;
double firstX=0, firstY=0;
std::string notice;
double stationX=0,stationY=0,stationGap=27;
bool crowded=false;
int job=-4, runs=0;
int duration=0,original=0,rejectId=-1;
int craftLimit=99;
bool failQueue=false,locked=false;
bool menu=false, placing=false, dispatch=false;
bool personal=false, hostBlocked=false, shared=false, fallen=false;
int hostRequests=0, guestRequests=0, buildTabs=0;
int cursorCount=0, stonePrice=7;
int storedStone=0;
bool unreadableStone=false,extraMaterials=false;
struct Preview {
    int id=0, owner=0, structure=-1;
    double x=0, y=0;
};
std::array<Preview,2> previews;
Preview* byOwner(int owner) {
    for (auto& preview:previews) if (owner && preview.owner==owner) return &preview;
    return nullptr;
}
Preview* byId(int id) {
    for (auto& preview:previews) if (id && preview.id==id) return &preview;
    return nullptr;
}
bool hasPreview() { return previews[0].id || previews[1].id; }
bool lockFurnace=false, badRecipe=false, noTable=false, cursorUnavailable=false;
bool landOpen[2]{}, landAvailable=true, rejectStructure=false;
int focusCalls=0, observations=0, verifiedStructure=0;
int requestCount=0, requested=3, mapTile[2]={-1,-1};
bool spoken=true;
int chestKind=0,opened=0,conversations=0,blocker=-4;
int chestSprite=1001;
bool usable=true,grounded=true,unloaded=false;
int animalCalls=0,animalDelay=0;
int captures=0,fairyHeals=0;
double guestHP=3,guestHPMax=3,guestEnergy=72,guestEnergyMax=72;
int charge=11, wallet=100, cooldown=0, specials=0;
int glyphs=0;
bool probeCrowd=false;
bool nativeGlyph=false,guestView=false;
bool animalDroid=false,missingDelay=false,rangeMissing=false;
double animalGap=16,animalAlpha=1;
int reqLength=2;
int piece=0,uses=0,area=yyc::kRoomGame,barrier=-4;
bool acting=false;
bool delayed=false;
int bundle=-4,door=-4,npcKind=48;
int changing=0,trips=0;
int keyUses=0,keyOwner=-4,missingKeyField=0;
double keyFreeze=0.;
int towerRoom=18,towerOffset=0,towerGear=0;
bool towerSolved=false,galaxyReward=false;
int displayEdge=-4;
double baseRadius=32;
double displayY=0,wave=0,guestY=0;
int payoutType=125, payoutLength=0, payout=0;
unsigned epoch=0;
const char* buildings[]={"industrial","furnace","forge","locked","farming","bridge"};
couch_input::Pad primary;
yyc::CInstance* guest=nullptr;
yyc::CInstance* host=nullptr;
}

namespace yyc {
struct CInstance { double x=0; };
RValue Real(double x) { RValue v{}; v.real=x; return v; }
double ToReal(const RValue& x) { return x.real; }
bool IsNumber(const RValue& x) { return x.kind==kReal; }
void Free(RValue*) {}
CInstance furnace;
CInstance collection;
CInstance npc{865};
CInstance chest{15};
CInstance resting{16}; bool flock=false;
CInstance puzzle{16};
CInstance display;
CInstance cursors[2];
CInstance* FindInstance(int id) {
    if(id==43) return fake::guest;
    if(id==917) return &collection;
    if(id==779 && flock) return &resting;
    if(id==8888) return &display;
    if(id==888) return &npc;
    if(id==778 && fake::piece) return &puzzle;
    if(id==777 && fake::chestKind) return &chest;
    if (fake::byId(id)) return &cursors[id-301];
    return id==100 ? &furnace : id==42 ? fake::host : nullptr;
}
bool IsDeactivated(const CInstance* p) { return fake::unloaded && (p==&npc || p==&chest); }
void PerformEvent(CInstance* instance,CInstance* player,int type,int which) {
    if(instance==&puzzle) {
        if(fake::piece>=65 && fake::piece<=69) {
            CHECK(fake::acting && player==fake::guest && type==kEvOther);
            if(fake::piece==65 && which==kEvUser0+1) {
                ++fake::fairyHeals;
                CHECK(fake::guestHP==1 && fake::guestHPMax==3);
                CHECK(fake::guestEnergy==12 && fake::guestEnergyMax==24);
                fake::guestHP=4;fake::guestEnergy=30;
            } else {
                CHECK(which==kEvUser0 && fake::grid[0].id==112 && fake::grid[0].amount==1);
                ++fake::captures;fake::grid[0].amount--;
                fake::grid[1]={fake::piece==65?63:75,1};
            }
            fake::piece=0;
            return;
        }
        if(fake::piece==131 || fake::piece==132 || fake::piece==167) {
            CHECK(fake::usable && !fake::menu && player==fake::host && !fake::acting);
            CHECK(type==kEvOther && which==kEvUser0+1);
            ++fake::specials;
            if(fake::piece==132) {
                CHECK(fake::wallet>=fake::charge);
                fake::wallet-=fake::charge;
            } else if(fake::piece==131) {
                CHECK(!fake::cooldown);
                fake::cooldown=60;
            }
            fake::menu=true;
            return;
        }
        if(fake::piece==71 || fake::piece==72 || fake::piece==73 || fake::piece==79) {
            CHECK(fake::acting && player==fake::guest && type==kEvOther && which==kEvUser0+1);
            CHECK(fake::usable && !fake::animalDelay && !fake::animalDroid);
            ++fake::animalCalls;
            if(fake::piece!=79) fake::animalDelay=1800;
            return;
        }
        if(fake::piece==210 || fake::piece==211) {
            CHECK(player==fake::host && !fake::acting && !fake::changing && !fake::menu);
            CHECK(type==kEvOther && which==kEvUser0+1 && fake::usable);
            CHECK(fake::piece==210?(fake::area==8 && !fake::towerSolved && !fake::towerOffset && !fake::towerGear):
                  (fake::area>=18 && fake::area<=21 && !fake::galaxyReward));
            ++fake::trips;fake::changing=287;
            return;
        }
        if(fake::piece==276 || fake::piece==165 || fake::piece==171 || fake::piece==185 ||
           fake::piece==192 || fake::piece==197 || fake::piece==198 || fake::piece==203) {
            CHECK(player==fake::host && !fake::acting && !fake::changing && !fake::menu);
            CHECK(type==kEvOther && which==kEvUser0+1);
            CHECK(fake::piece==276?fake::area!=8:(fake::area==8 && fake::usable));
            ++fake::trips;fake::changing=287;
            return;
        }
        CHECK(type==kEvOther && which==kEvUser0+1 && fake::piece>0 && fake::usable);
        if(fake::piece==75) {
            CHECK(player==fake::host && !fake::acting && !fake::changing && !fake::menu);
            CHECK(fake::area>=14 && fake::area<=17 && !fake::missingKeyField &&
                  !fake::keyFreeze && fake::keyOwner==kNoOne);
            ++fake::keyUses;
            fake::keyOwner=42;
            return;
        }
        if(fake::piece==166 || fake::piece==172 || fake::piece==186) {
            CHECK(player==fake::host && !fake::acting);
            CHECK(fake::area==(fake::piece==186?22:fake::piece==166?23:24));
            ++fake::uses;
            fake::menu=!fake::delayed;
            return;
        }
        const bool bell=fake::piece==191;
        CHECK(player==(bell?fake::host:fake::guest) && fake::acting!=bell);
        ++fake::uses;
        return;
    }
    if(instance==&npc || instance==&chest) {
        CHECK(player==fake::host && type==kEvOther && which==kEvUser0+1 && fake::usable && !fake::unloaded);
        if(instance==&chest && fake::chestKind==153) CHECK(fake::area==16 && fake::keyFreeze==0.);
        if(instance==&npc) ++fake::conversations;
        else {CHECK(fake::grounded);++fake::opened;fake::usable=false;}
        fake::menu=!fake::delayed;
        return;
    }
    CHECK(instance==&furnace && type==kEvOther && which==kEvUser0+1);
    ++fake::callbacks;
    if (fake::dispatch) fake::menu=true;
}
double GetBuiltinReal(CInstance* actor,uint32_t key) {
    if(actor==&resting) {
        if(key==va::YYVar_object_index) return 71;
        if(key==va::YYVar_id) return 779;
        if(key==va::YYVar_y) return 8;
        if(key==va::YYVar_x) return puzzle.x;
    }
    if(flock && actor==&puzzle && key==va::YYVar_y) return 18;
    if(actor==&furnace && key==va::YYVar_y) return fake::stationY;
    if(actor==&furnace && key==va::YYVar_bbox_top) return fake::stationY-32;
    if(actor==&npc && key==va::YYVar_bbox_top) return -10;
    if(actor==&display) {
        if(key==va::YYVar_object_index) return 271;
        if(key==va::YYVar_bbox_left) return puzzle.x-fake::baseRadius;
        if(key==va::YYVar_bbox_right) return puzzle.x+fake::baseRadius;
        if(key==va::YYVar_bbox_top) return fake::displayY-32;
        CHECK(key==va::YYVar_bbox_bottom);return fake::displayY+32;
    }
    if(actor==fake::guest && key==va::YYVar_y) return fake::guestY;
    if(actor==&puzzle && key==0x01AD8BA8) { CHECK(fake::piece==172);return fake::displayY; }
    if(actor==&puzzle && key==va::YYVar_y && fake::piece==172) return fake::displayY+fake::wave;
    if(actor==&collection) {
        if(key==va::YYVar_object_index) return fake::payoutType;
        if(key==va::YYVar_id) return 917;
        return key==va::YYVar_x ? fake::guest->x : 0;
    }
    if (key==va::YYVar_room) return fake::area;
    if(actor==&puzzle && key==va::YYVar_bbox_top) return -12;
    if(actor==&puzzle && key==0x01AD8790)return fake::animalAlpha;
    if(actor==&puzzle && key==va::YYVar_id) return 778;
    if(actor==&puzzle && key==va::YYVar_object_index) return fake::piece;
    if(actor==&npc || actor==&chest) {
        if(key==va::YYVar_id) return actor==&npc?888:777;
        if(key==va::YYVar_object_index) return actor==&npc?fake::npcKind:fake::chestKind;
        if(key==va::YYVar_sprite_index) return actor==&chest?fake::chestSprite:1001;
    }
    for(int i=0;i<2;++i) if(actor==&cursors[i]) {
        const auto& preview=fake::previews[i];
        CHECK(preview.id==301+i);
        if (key==va::YYVar_object_index) return 282;
        if (key==va::YYVar_x) return preview.x;
        if (key==va::YYVar_y) return preview.y;
        CHECK(key==va::YYVar_id);
        return preview.id;
    }
    if (key==va::YYVar_object_index) return actor==&furnace ? 109 : 22;
    if (key==va::YYVar_x) return actor==&furnace ? fake::stationX : actor->x;
#ifdef COUCH_FOUR
    if (actor==&npc && key==va::YYVar_y) return fake::npcY;
#endif
    if (key==va::YYVar_y) return 0;
    CHECK(key==va::YYVar_id);
    return actor==&furnace ? 100 : actor==fake::guest ? 43 : 42;
}
int buffRows=0,buffMask=0,buffReads=0,buffSkip=-1;
bool GetVar(int id,int slot,RValue* out) {
    if(id==43 && (slot==0x573 || slot==0x576 || slot==0x1df || slot==0x1e2)) {
        *out=Real(slot==0x573?fake::guestHP:slot==0x576?fake::guestHPMax:
                  slot==0x1df?fake::guestEnergy:fake::guestEnergyMax);
        return true;
    }
    if(slot==0xD2 && id==42) {out->kind=kArray;out->i32=902;return buffRows!=0;}
    if(id==42 && (slot==0x1df || slot==0x1e2)) {
        *out=Real(slot==0x1df?fake::hostEnergy:fake::hostLimit);
        return fake::directEnergy;
    }
    if(id==42 && (slot==0x573 || slot==0x576)) { *out=Real(slot==0x573?fake::hostHp:fake::hostMax); return true; }
    if(id==917 && slot==(fake::payoutType==125?0x146:0xf8)) {out->kind=kArray;out->i32=73;return true;}
    if(id==779 && (slot==0x8ca || slot==0x6df)) {*out=Real(slot==0x8ca?1:120);return true;}
    if(id==100 && slot==0x8D0) return false;
    if(id==888 && slot==0x8D0) return false;
    if(id==42 && slot==0x10c) {*out=Real(fake::wallet);return true;}
    if((id==778 || id==917) && slot==0x8D0) {out->kind=kArray;out->i32=75;return true;}
    if(id==778 && slot==0x8CF) {*out=Real(7);return true;}
    if(id==778 && slot==0x133) {*out=Real(fake::cooldown);return true;}
    if(id==778 && slot==0x139) {*out=Real(fake::charge);return true;}
    if(id==778 && slot==0x6df) {*out=Real(fake::animalDelay);return !fake::missingDelay;}
    if(id==778 && slot==0x856) {*out=Real(fake::animalDroid);return true;}
    if(id==778 && fake::piece==210 && (slot==0x68c || slot==0x68d || slot==0x690)) {
        *out=Real(fake::towerRoom+(slot==0x68d?0:slot==0x68c?fake::towerOffset-14:fake::towerGear+11));
        return true;
    }
    if(id==777 && fake::chestKind==153 && slot==0x443) {*out=Real(fake::keyFreeze);return true;}
    if(id==778 && fake::piece==75 && (slot==0x435 || slot==0x443)) {
        *out=Real(slot==0x435?fake::keyOwner:fake::keyFreeze);
        return fake::missingKeyField!=slot;
    }
    if(id==778 && (slot==0x8ca || slot==0x7d8)) {*out=Real(slot==0x8ca?fake::usable:!fake::usable);return true;}
    if((id==778 && slot==0x6AF) || (id==777 && slot==0x129)) {*out=Real(fake::bundle);return true;}
    if((id==888 || id==777) && slot==0x8ca){*out=Real(fake::usable);return true;}
    if(id==777 && slot==0x54d){*out=Real(fake::grounded);return true;}
    if(id==888 && slot==0x55a){*out=Real(fake::spoken);return true;}
    if(id==888 && slot==0x5cb){out->kind=kArray;out->i32=72;return true;}
    if (auto* p=fake::byId(id); p && slot==0x836) {
        ++fake::verifiedStructure;
        *out=Real(fake::rejectStructure?-1:p->structure); return true;
    }
    if (id==200 && slot==0x83E) {
        if (fake::noTable) return false;
        out->kind=kArray; out->i32=10; return true;
    }
    if(id==200 && slot==0x839) {out->kind=kArray;out->i32=17;return true;}
    if(id==42 && slot==0x897) { *out=Real(15); return true; }
    if(id==42 && slot==0x89C) { *out=Real(fake::selected); return true; }
    if(id==42 && slot==0x603) { *out=Real(8); return true; }
    if(id==42 && slot==0x7BD) { *out=Real(fake::points); return true; }
    if ((id==42 || id==43) && slot==0x535) {
        if(id!=42 || fake::equipment.empty()) return false;
        out->kind=kArray;out->i32=76;return true;
    }
    if (id==200 && slot==0x5cc) { out->kind=kArray; out->i32=2; return true; }
    if (id==100 && slot==0x14c) { *out=Real(fake::duration); return true; }
    if (id==100 && slot==0x149) { *out=Real(fake::original); return true; }
    if (id==100 && slot==0x146) { out->kind=kArray; return true; }
    if(id==100 && slot==0x836) return false; // no native station catalogue in this fixture
    CHECK(id==42 && slot==0x5A4);
    *out=Real(7);
    return true;
}
void SetVar(int id,int slot,RValue* v) {
    if(id==43 && (slot==0x573 || slot==0x576 || slot==0x1df || slot==0x1e2)) {
        auto& field=slot==0x573?fake::guestHP:slot==0x576?fake::guestHPMax:
                    slot==0x1df?fake::guestEnergy:fake::guestEnergyMax;
        field=ToReal(*v);
        return;
    }
    if(id==42 && slot==0x1df) {CHECK(fake::directEnergy);fake::hostEnergy=ToReal(*v);return;}
    if(id==42 && slot==0x573) { CHECK(v->real<=fake::hostMax);fake::hostHp=v->real;return; }
    if(id==42 && slot==0x89C) {
        CHECK(v->real>=0 && v->real<4);
        fake::selected=int(v->real); return;
    }
    if (auto* p=fake::byId(id); p && slot==0x836) {
        CHECK(p->structure==-1);
        p->structure=int(v->real);
        return;
    }
    CHECK(id==100 && (slot==0x149 || slot==0x14c));
    (slot==0x149?fake::original:fake::duration)=int(v->real);
}
void SetVarAt(int id,int slot,int i,RValue* v) {
    CHECK(id==100 && slot==0x146 && (i==0 || i==1));
    if (fake::failQueue && !i && v->real>0) return;
    (i?fake::runs:fake::job)=int(v->real);
}
bool GetVarAt(int id,int slot,int i,RValue* v) {
    if(slot==0xD2 && id==42) {
        const int row=i/kArray2dStride;
        CHECK(i%kArray2dStride==0 && row>=0 && row<buffRows && row<16 && row!=buffSkip);
        ++buffReads;*v=Real((buffMask>>row)&1);return true;
    }
    CHECK(id==100 && slot==0x146 && (i==0 || i==1));
    *v=Real(i?fake::runs:fake::job);return true;
}
double CallReal(CInstance*, const char* fn, std::initializer_list<double> args) {
    const std::string name(fn);
    const auto a=args.begin();
    if(name=="sprite_exists" && (a[0]==891 || a[0]==761)) return 1;
#ifdef COUCH_FOUR
    if(fake::menuSurvey && name=="sprite_exists" && a[0]>=10000 && a[0]<10000+fake::menuItems) return 1;
#endif
    if(name=="sprite_get_number" && a[0]==891) return 5;
    if(name=="sprite_get_width" || name=="sprite_get_height") return a[0]==891?100:32;
    if(name=="instance_number" && a[0]==47) return fake::requestCount;
    if(name=="instance_number" && a[0]==282)
        return int(fake::placing)+int(fake::previews[0].id!=0)+int(fake::previews[1].id!=0);
    if(name=="instance_find" && a[0]==47) return 888;
    if (name=="instance_find") return 200;
    if(args.size() && a[0]>=501 && a[0]<=504 && name.rfind("ds_",0)==0) {
        if(name=="ds_exists") return a[1]==kDsTypeList;
        const int size=a[0]==501?3:a[0]==502?1:0;
        if(name=="ds_list_size") return size;
        CHECK(name=="ds_list_find_value" && a[1]>=0 && a[1]<size);
        return a[0]==501?1+a[1]:5;
    }
    if(args.size() && a[0]==15 && name.rfind("ds_",0)==0) {
        if(name=="ds_exists") return a[1]==kDsTypeList;
        if(name=="ds_list_size") return 4;
        CHECK(name=="ds_list_find_value");
        return fake::toolbar.at(size_t(a[1]));
    }
    if (name=="instance_destroy") {
        CHECK(args.size()==1);
        auto* p=fake::byId(int(a[0]));
        CHECK(p && !p->owner);
        *p={};
        return 0;
    }
    if (name=="instance_create_depth") {
        CHECK(args.size()==4 && a[2]==-10001 && a[3]==282 && !fake::placing);
        if (fake::cursorUnavailable) return kNoOne;
        const int index=fake::previews[0].id?1:0;
        auto& p=fake::previews[index];
        CHECK(!p.id);
        p={301+index,0,-1,a[0],a[1]};
        ++fake::cursorCount;
        return p.id;
    }
    if (name=="instance_exists") {
        if(a[0]==24 || a[0]==27 || a[0]==45) return fake::bossActive;
        if(a[0]==287 || a[0]==324) return fake::changing==a[0];
        CHECK(args.size()==1 && (a[0]==282 || a[0]==229 || a[0]==215));
        return a[0]==282 && (fake::placing || fake::hasPreview());
    }
    if (name=="instance_nearest") {
        CHECK(args.size()==3);
        if(flock && a[2]==71) return std::abs(a[1]-8)<std::abs(a[1]-18)?779:778;
        if(a[2]==47) return fake::requestCount?888:kNoOne;
        if(a[2]>=150 && a[2]<=153) return fake::chestKind==a[2]?777:kNoOne;
        if((a[2]>=65 && a[2]<=73) || a[2]==79 || a[2]==75 || (a[2]>=164 && a[2]<=207) || a[2]==210 || a[2]==211 || a[2]==276)
            return fake::piece==a[2]?778:kNoOne;
        if (a[2]==109 || a[2]==obj::parStructure) {
            if(fake::probeCrowd && a[0]>fake::guest->x+12) return 100;
            if(fake::piece==112 || fake::piece==125) return 917;
            if(fake::piece==131 || fake::piece==132) return 778;
            if(fake::crowded && a[0]<fake::stationX-4) return kNoOne;
            return 100;
        }
        CHECK(a[2]==281); return kNoOne; // no loose drops
    }
    if(name=="collision_line") {
        if(a[4]==276) {CHECK(args.size()==7 && fake::area>=22 && fake::area<=24);return fake::door;}
        CHECK(args.size()==7 && (a[4]==271 || a[4]==195));
        if(fake::blocker==8888 && a[4]==271 && a[2]!=puzzle.x) return fake::displayEdge;
        return a[4]==195?fake::barrier:fake::blocker;
    }
    if(name=="object_is_ancestor") { CHECK(a[0]==fake::npcKind && a[1]==47);return 1; }
    CHECK(args.size()>=1 && a[0]==7);
    if (name=="ds_exists") { CHECK(args.size()==2 && a[1]==5); return fake::available; }
    CHECK(fake::available);
    if (name=="ds_grid_width") return 40;
    if (name=="ds_grid_height") return fake::height;
    CHECK(name=="ds_grid_get" && args.size()==3 && a[1]>=0 && a[1]<40 && (a[2]==0 || a[2]==1));
    const auto& cell=fake::grid.at(size_t(a[1]));
    return a[2]==0 ? cell.id : cell.amount;
}
RValue handle(int id,uint32_t kind=kArray) {
    RValue r{}; r.kind=kind; r.i32=id; return r;
}
RValue* GlobalVar(int key) {
    static RValue skills=handle(74);
    static RValue unlocked=handle(77),progress=handle(78);
    static RValue treasures=Real(4);
    if(key==0x41a) return &unlocked;
    if(key==0x415) return &progress;
    if(key==0x8ba) return &treasures;
    return key==slot::skillUnlocked && !fake::missingSkills?&skills:nullptr;
}
int lengthOf(int id) {
#ifdef COUCH_FOUR
    if(fake::menuSurvey && id==2) return fake::menuItems;
#endif
    if(id==77 || id==78) return 103;
    if(id==76) return int(fake::equipment.size());
    if(id==75) return 10;
    if(id==74) return fake::skillCount;
    if(id==73) return fake::payoutLength;
    if(id==72) return fake::reqLength;
    if (id==10) return 6;
    if (id==17) return 4;
    if (id>=11 && id<=16) return 15;
    if (id==20) return 0;
    if (id==21) return 2;
    if (id==22 || id==32) return 4;
    if (id==31 && fake::badRecipe) return 1;
    if (id==31 && fake::extraMaterials) return 10;
    return id==2?100:id>=100?7:id==4?4:2;
}
RValue ArrayElement(RValue* array,int index) {
    CHECK(array->kind==kArray && index>=0 && index<lengthOf(array->i32));
#ifdef COUCH_FOUR
    if(fake::menuSurvey){
        if(array->i32==72 && index==0) return Real(fake::requestItem);
        const int id=array->i32-100;
        if(id>=0 && id<fake::menuItems){
            if(index==0) return Real(10000+id);
            if(index==1) return handle(20000+id,kString);
            if(index==3) return Real(fake::noPrice?-1.:id*.25);
        }
    }
#endif
    if(array->i32==77) return Real(fake::featUnlocked.at(index));
    if(array->i32==78) return Real(fake::featProgress.at(index));
    if(array->i32==75) {CHECK(index==9);return Real(fake::nativeGlyph);}
    if(array->i32==76) return Real(fake::equipment.at(index));
    if(array->i32==74) return Real(fake::tree.at(index));
    if(array->i32==73) {CHECK(index==(fake::payoutType==125?1:0));return Real(fake::payout);}
    if (array->i32==72) return Real(index?fake::requested:0);
    if (array->i32==10) return handle(11+index);
    if (array->i32==17) return Real(501+index);
    if (array->i32>=11 && array->i32<=16) {
        const int row=array->i32-11;
        const bool group=row==0 || row==4;
        if (index==0) return Real(-1);
        if (index==1) return Real(group?0:108+row);
        if (index==2) return handle(600+row,kString);
        if (index==5) return handle(group?20:row==2?22:21);
        CHECK(index==14); return handle(606,kString);
    }
    if (array->i32==31) {
        const int recipe[]={1,fake::stonePrice,2,1,3,1,4,1,0,13};
        return Real(recipe[index]);
    }
    if (array->i32==32) { const int recipe[]={0,4,1,1};return Real(recipe[index]); }
    if (array->i32==35) return Real(index==0 ? 0 : 3);
    if (array->i32==2) {
        RValue row{}; row.kind=kArray; row.i32=100+index; return row;
    }
    if (array->i32>=100) {
        if(index==3 && array->i32==154) return Real(2.5);
        if(index==4 || index==5) {
            if(fake::invalidMeal) return handle(700,kString);
            return Real(index==4 ? fake::mealHp : fake::mealEnergy);
        }
        if (index==1 && array->i32<=101) return handle(700+array->i32-100,kString);
        if (index==6) { RValue r{}; r.kind=kArray; r.i32=array->i32==104?3:4; return r; }
        return Real(-1);
    }
    if (array->i32==3) return Real(index==0 ? 0 : 2);
    if (array->i32==4) { const int recipe[]={1,2,4,1};return Real(recipe[index]); }
    CHECK(array->kind==kArray && (index==0 || index==1));
    return Real(index==0 ? fake::job : fake::runs);
}
RValue String(const char* text) {
    if(std::string(text)=="energy" || std::string(text)=="energyMax") {
        RValue r{};r.kind=kString;r.i32=std::string(text)=="energy"?810:811;return r;
    }
    CHECK(std::string(text)=="objNewBuilding" || std::string(text)=="objFurnace");
    RValue r{}; r.kind=kString; r.i32=std::string(text)=="objFurnace"?109:282; return r;
}
std::string ToString(const RValue& r) {
    if (r.kind!=kString) return {};
#ifdef COUCH_FOUR
    if(fake::menuSurvey){
        if(r.i32>=40000) return "task "+std::to_string(r.i32-40000);
        if(r.i32>=30000) return "goal "+std::to_string(r.i32-30000);
        if(r.i32>=25000){
            const int quarter=r.i32-25000;
            constexpr const char* tails[]={"",".25",".5",".75"};
            return std::to_string(quarter/4)+tails[quarter%4];
        }
        if(r.i32>=20000) return "sample "+std::to_string(r.i32-20000);
    }
#endif
    if (r.i32>=600 && r.i32<=605) return fake::buildings[r.i32-600];
    if (r.i32==112) return "objFishTrap";
    if (r.i32==125) return "objBank";
    if (r.i32==131) return "objShrine";
    if (r.i32==132) return "objSlotMachine";
    if (r.i32==167) return "objGiantBeet";
    if (r.i32==606) return "Forager";
    if (r.i32==700) return "wood";
    if (r.i32==701) return "stone";
    if (r.i32==702) return "first feat";
    if (r.i32==703) return "fill your pack*then discover an island";
    if (r.i32==704) return "2.5";
    return r.i32==109 ? "objFurnace" : "objNewBuilding";
}
static void __cdecl Marker(RValue*, CInstance*, CInstance*, int, RValue*) {CHECK(false);}
BuiltinFn BuiltinAddress(const char* name) {
    CHECK(std::string(name)=="variable_instance_set");
    return fake::namedEnergy ? Marker : nullptr;
}
bool CallBuiltin(const char* name,CInstance* self,int argc,RValue* arg,RValue* result) {
    if(std::string(name)=="string") {
#ifdef COUCH_FOUR
        if(fake::menuSurvey){
            CHECK(argc==1 && IsNumber(*arg) && ToReal(*arg)>=0 && ToReal(*arg)<fake::menuItems);
            *result=handle(25000+int(ToReal(*arg)*4),kString);
            return true;
        }
#endif
        CHECK(argc==1 && IsNumber(*arg) && ToReal(*arg)==2.5);
        *result=handle(704,kString);
        return true;
    }
    if(std::string(name)=="distance_to_object") {
        if(self==&furnace) {
            CHECK(argc==1 && (arg[0].real==43 || arg[0].real==42));
            *result=Real(fake::stationGap);return !fake::rangeMissing;
        }
        CHECK(self==&puzzle && argc==1 && (arg[0].real==43 || arg[0].real==42));
        *result=Real(fake::animalGap);return !fake::rangeMissing;
    }
    if(argc>0 && arg[0].kind==kArray && arg[0].i32==902) {
        if(std::string(name)=="array_height_2d"){*result=Real(buffRows);return true;}
        CHECK(std::string(name)=="array_length_2d" && argc==2);
        *result=Real(arg[1].real==buffSkip?0:4);return true;
    }
    if(std::string(name).find("variable_instance_")==0) {
        CHECK(fake::namedEnergy && arg[0].real==42 && arg[1].kind==kString && (arg[1].i32==810 || arg[1].i32==811));
        if(std::string(name)=="variable_instance_set") {
            CHECK(argc==3 && arg[1].i32==810 && arg[2].real<=fake::hostLimit);
            fake::hostEnergy=arg[2].real;
        } else {
            CHECK(argc==2);
            *result=Real(std::string(name)=="variable_instance_exists"?1:arg[1].i32==810?fake::hostEnergy:fake::hostLimit);
        }
        return true;
    }
    if (std::string(name)=="asset_get_index") {
        CHECK(argc==1 && ToString(*arg)=="objNewBuilding"); *result=Real(282); return true;
    }
    if (std::string(name)=="object_get_name") {
        if(ToReal(*arg)==112 || ToReal(*arg)==125 || ToReal(*arg)==131 || ToReal(*arg)==132 || ToReal(*arg)==167) {
            result->kind=kString;result->i32=int(ToReal(*arg));return true;
        }
        CHECK(argc==1 && ToReal(*arg)==109); *result=String("objFurnace"); return true;
    }
    CHECK(arg->kind==kArray);
    CHECK(std::string(name)=="array_length_1d" && argc==1);
    *result=Real(lengthOf(arg->i32)); return true;
}

RValue* __cdecl StructureGet(CInstance*,CInstance*,RValue* result,int argc,RValue** args) {
    CHECK(argc==2);
    const int row=int(args[0]->real);
    CHECK(row==1 || row==2 || row==3 || row==5);
    const bool unlocked=row!=3 && !(row==1 && fake::lockFurnace);
    if (args[1]->real==11) *result=Real(unlocked);
    else {
        CHECK(args[1]->real==5 && unlocked);
        *result=handle(30+row);
    }
    return result;
}
RValue* __cdecl MaxBuild(CInstance*,CInstance*,RValue* result,int argc,RValue** args) {
    CHECK(argc==1);
    const int row=int(args[0]->real);
    CHECK((row==1 && !fake::lockFurnace) || row==2 || row==5);
    const int wood=fake::grid[0].amount, stone=fake::grid[1].amount+fake::storedStone;
    *result=Real(row==1?stone/fake::stonePrice:row==2?(std::min)(wood/4,stone):wood/3);
    return result;
}
RValue* __cdecl ItemGet(CInstance*,CInstance*,RValue* result,int argc,RValue** args) {
    CHECK(argc==2);
    if(args[1]->real==7) { *result=Real(300); return result; }
    CHECK(args[1]->real==12);
    *result=Real(fake::locked ? 0 : 1); return result;
}
RValue* __cdecl MaxCraft(CInstance*,CInstance*,RValue* result,int argc,RValue**) {
    CHECK(argc==1);
    *result=Real(fake::craftLimit); return result;
}

RValue* __cdecl Count(CInstance*,CInstance*,RValue* result,int argc,RValue** args) {
    CHECK(argc==1);
    if(args[0]->real==1 && fake::unreadableStone) { *result=handle(701,kString);return result; }
    int total=0;
    for (const auto& cell:fake::grid) if (cell.id==args[0]->real) total+=cell.amount;
    if(args[0]->real==1) total+=fake::storedStone;
    *result=Real(total);
    return result;
}
RValue* __cdecl Remove(CInstance* first,CInstance*,RValue* result,int argc,RValue** args) {
    CHECK(argc==1 || argc==2);
    ++fake::debits;
    if(fake::nestedFairy) CHECK(!coop::couch_items::TryFairy(first));
#ifdef COUCH_FOUR
    if(const int seat=fake::rejoinDuringDebit) {
        fake::rejoinDuringDebit=0;
        coop::party::Leave(seat);
        coop::party::Bind(seat,seat-1);
    }
#endif
    for (auto& cell:fake::grid) {
        if (cell.id!=args[0]->real || cell.amount<1) continue;
        if (!fake::rejectRemoval && fake::rejectId!=cell.id) cell.amount-=argc==1?1:int(args[1]->real);
        return result;
    }
    CHECK(false);
    return result;
}
RValue* __cdecl Gain(CInstance*,CInstance*,RValue* result,int argc,RValue** args) {
    CHECK(argc==2);
    for (auto& cell:fake::grid) if (cell.id==args[0]->real) {cell.amount+=int(args[1]->real);return result;}
    CHECK(false);return result;
}
// All script calls stay inside this executable, including failures.
RValue* __cdecl MenuState(CInstance*,CInstance*,RValue* result,int argc,RValue**) {
    CHECK(argc==0); *result=Real(fake::menu?1:0); return result;
}
template<> EventFn At<EventFn>(uint32_t) {
    CHECK(false); return nullptr; // fixture never spawns drops
}
RValue* __cdecl MealAward(CInstance* first,CInstance* other,RValue* result,int argc,RValue** args) {
    CHECK(first==fake::host && other==first && argc==1 && IsNumber(*args[0]));
    fake::mealXp+=int(ToReal(*args[0]));
    return result;
}
RValue* __cdecl GalaxyCheck(CInstance* first,CInstance* other,RValue* result,int argc,RValue** args) {
    CHECK(first==&puzzle && other==first && fake::usable);
    if(fake::piece==211) {
        CHECK(fake::area>=18 && fake::area<=21 && argc==1 && ToReal(*args[0])==150);
        *result=Real(fake::galaxyReward);
    } else {
        CHECK(fake::piece==210 && fake::area==8 && fake::towerRoom>=18 && fake::towerRoom<=21);
        CHECK(argc==2 && !fake::towerGear && !fake::towerOffset &&
              ToReal(*args[0])==fake::towerRoom+11 && ToReal(*args[1])==2.);
        *result=Real(fake::towerSolved?1:kNoOne);
    }
    return result;
}
RValue* __cdecl Glyph(CInstance* actor,CInstance*,RValue* result,int argc,RValue** args) {
    CHECK(actor==fake::guest && (!argc || (argc==1 && ToReal(*args[0])==18)));
    *result=Real(argc?2:891);return result;
}
RValue* __cdecl FeatData(CInstance* first,CInstance* other,RValue* result,int argc,RValue** args) {
    CHECK(first==fake::host && other==first && argc==2);
    const int id=int(ToReal(*args[0])),field=int(ToReal(*args[1]));
    CHECK(id>=0 && id<103 && (field==0 || field==1));
    if(field==0) {
        CHECK(fake::featUnlocked.at(id)==1);
        ++fake::featNameReads;
    }
    *result=handle(702+field,kString);
#ifdef COUCH_FOUR
    if(fake::menuSurvey) *result=handle((field?40000:30000)+id,kString);
#endif
    return result;
}
RValue* __cdecl LandsOwned(CInstance* first,CInstance* other,RValue* result,int argc,RValue**) {
    CHECK(first==fake::host && other==first && argc==0);
    *result=Real(3);
    return result;
}
template<> ScriptFn At<ScriptFn>(uint32_t address) {
    if(address==0x004ef1c0) return LandsOwned;
    if(address==0x008396d0) return FeatData;
    if(address==0x004E3F60 || address==0x00789850) return Glyph;
    if(address==0x006CA490 || address==0x004D04A0) return GalaxyCheck;
    if(address==0x006B9160 && fake::summon) return fake::summon;
    if (address==0x00730600) return MealAward;
    if (address==0x0070DD60) return StructureGet;
    if (address==0x00840EA0) return MaxBuild;
    if (address==0x00835040) return MenuState;
    if (address==0x006C5F10) return ItemGet;
    if (address==0x006AC690) return Gain;
    if (address==0x008406F0) return MaxCraft;
    if (address==0x006AB090) return Count;
    CHECK(address==script::RemoveItem);
    return Remove;
}
}

#include "couch_bag.cpp"
namespace coop::couch_trade {
void Reset(){}
int Bookmark(int) {return -1;}
bool Resume(yyc::CInstance*,yyc::CInstance*,int,int) {CHECK(false);return false;}
bool Supports(yyc::CInstance*) {return false;}
bool Inspect(yyc::CInstance*,yyc::CInstance*,int) {CHECK(false);return false;}
// Set only by the four-seat dispatch test. Step below deliberately
// fails if an extra player can pass raw Y to the native trade event.
bool guestPreview=false;
bool Active(int owner) {return owner==2 && guestPreview;}
void Close(int owner) {if(owner==2) guestPreview=false;}
bool Step(yyc::CInstance*,yyc::CInstance*,const couch_input::Pad&,int) {CHECK(false);return false;}
void Draw(yyc::CInstance*,bool,int) { CHECK(false); }
}
namespace coop::couch_skills {
bool Purchase(yyc::CInstance* first,int skill,int owner) {
    CHECK(first && first==fake::host);
    CHECK((owner==1 || owner==2) && fake::points>0 && fake::tree.at(skill)==1);
    ++fake::skillCalls;
    fake::skillOwner=owner;
    if(fake::rejectSkill) return false;
    ++fake::purchases;--fake::points;fake::tree[skill]=2;
    return true;
}
}

#include "couch_craft.cpp"
#include "couch_build.cpp"

// Model only the private cursor lifetime. The native object, movement,
// collision, payment and completion events require an actual game runtime.
namespace coop::couch_place {
bool Active(int owner) { return fake::byOwner(owner)!=nullptr; }
#ifdef COUCH_FOUR
int Count() { return int(Active(1))+int(Active(2)); }
#endif
void Begin(yyc::CInstance* first,int id,int structure,int owner) {
    CHECK(first && !Active(owner) && (owner==1 || owner==2));
    auto* p=fake::byId(id);
    CHECK(p && !p->owner && p->structure==structure);
    p->owner=owner;
}
void Close(int owner) {
    if(auto* p=fake::byOwner(owner)) *p={};
}
void Step(const couch_input::Pad& pad,int owner) {
    if (!pad.connected || (pad.pressed & XINPUT_GAMEPAD_B)) Close(owner);
}
void Draw(int,bool) {}
yyc::CInstance* Focus(int owner) { return Active(owner)?yyc::FindInstance(fake::byOwner(owner)->id):nullptr; }
}
namespace coop::couch_land {
int Selection(int owner) { return Active(owner)?24:-1; }
bool Resume(yyc::CInstance* first,int owner,int tile) {return tile==24 && Open(first,owner);}
int Marker(int owner){return fake::mapTile[owner-1];}
bool ToggleMarker(int owner,int tile) {
    auto& n=fake::mapTile[owner-1];n=n==tile?-1:tile;
    return n>=0;
}
bool Active(int owner) { return (owner==1 || owner==2) && fake::landOpen[owner-1]; }
bool Open(yyc::CInstance* first,int owner) {
    CHECK(first && couch_build::Active(owner));
    fake::landOpen[owner-1]=fake::landAvailable;
    return Active(owner);
}
void Close(int owner) { if (Active(owner)) fake::landOpen[owner-1]=false; }
bool Step(yyc::CInstance* first,const couch_input::Pad& pad,int owner) {
    CHECK(first && Active(owner) && couch_build::Active(owner));
    if (!pad.connected || (pad.pressed & XINPUT_GAMEPAD_B)) {
        Close(owner);
        return false;
    }
    // A stays on the private map. Only a filtered Y edge requests
    // the native map, exactly as in the actual land panel.
    return (pad.pressed & XINPUT_GAMEPAD_Y)!=0;
}
void Draw(int,bool) {}
void Observe(yyc::CInstance* first) { CHECK(first); ++fake::observations; }
void Reset() {
    Close(1); Close(2);
    fake::focusCalls=fake::observations=0;
}
void FocusSign(yyc::CInstance* first) {
    CHECK(first && fake::menu && !Active(1) && !Active(2));
    ++fake::focusCalls;
}
}

namespace coop::home {
#ifdef COUCH_FOUR
bool StorePersonal(int seat,const Personal& options){
    CHECK(party::Valid(seat));
    Config().personal[seat-1]=options;
    return true;
}
bool StorePins(int seat,const belt::Pins& pins){
    CHECK(party::Valid(seat) && belt::Valid(pins));
    Config().pins[seat-1]=pins;
    return true;
}
Partner& Data(int seat){static std::array<Partner,3> records{};return records.at(seat-2);}
Partner& Data(){return Data(party::Seat());}
void Dirty(int seat){CHECK(seat>=2 && seat<=4);++fake::dirty;}
#else
Partner& Data() { static Partner p; return p; }
#endif
Settings& Config() { static Settings s; return s; }
#ifndef COUCH_MENU_INTEGRATION
int Color(int) { return 0; }
bool SettingsOpen() { return false; }
void Notify(const std::string& msg,int) { fake::notice=msg; }
#endif
void Dirty() { ++fake::dirty; }
}
namespace coop::gui {
void Box9(int,int,const Rect& r,double,double,int){Fill(r,0,1.);}
void Frame(const Rect&,int,double) {}
void SpritePart(int sprite,int index,double,double,double w,double h,double,double,double sx,double sy,int) {
#ifdef COUCH_FOUR
    if(fake::menuSurvey) {
        CHECK(w>0 && h>0 && sx>0 && sy>0);
        fake::drawnIcons.emplace_back(sprite,index);
    }
#endif
    if(sprite==891) {
        CHECK(index==2 && w==100 && h==100 && sx==sy);
        CHECK(sx==((fake::piece>=65 && fake::piece<=69) || fake::piece==71?1./6.:.14));
        ++fake::glyphs;
    }
}
#ifndef COUCH_MENU_INTEGRATION
double GuiWidth() { return 1280; }
double GuiHeight() { return 720; }
void Text(double x,double y,const std::string&,double,int,int) {
    if (!fake::labels++) { fake::firstX=x; fake::firstY=y; }
}
void Fill(const Rect&,int,double) {}
#endif
}
namespace coop { void Log(const char*,...) {} }
namespace coop::couch {
bool Active() { return fake::dispatch; }
bool P1Down() { return fake::fallen; }
RescueMeter RescueState() {return {};}
bool NativeDeathActive() {return false;}
bool HostCueHidden(){return fake::guestView;}
bool GuestCueAllowed(yyc::CInstance*) {return true;}
}
namespace coop::puppet {
yyc::CInstance* Instance(net::PeerId id) {
#ifdef COUCH_FOUR
    if(fake::aidActors) {
        CHECK(id>=1 && id<=3);
        return int(id)+1==fake::absentSeat?nullptr:fake::guest;
    }
#endif
    CHECK(id==couch::GuestPeer()); return fake::guest;
}
void BeginActing(net::PeerId peer) { CHECK(peer==couch::kPeer && !fake::acting);fake::acting=true; }
void EndActing() { CHECK(fake::acting);fake::acting=false; }
}
#ifndef COUCH_MENU_INTEGRATION
namespace couch_input {
const Pad& Primary() { return fake::primary; }
unsigned FocusEpoch() {return fake::epoch;}
void GuardGuestExit() {}
void GuardHostAction() {}
void Personal(bool available,bool open) {
    CHECK(available || !open);
    fake::personal=available; fake::hostBlocked=open;
}
void FullMenu() { CHECK(fake::personal && !fake::hostBlocked); ++fake::hostRequests; }
void SetSharedMenu(bool active,bool openBag) {
    fake::shared=active;
    if (openBag) { CHECK(active); ++fake::guestRequests; }
}
bool SharedMenu() { return fake::shared; }
void BuildTab() { ++fake::buildTabs; }
}

// Exercise the real private browser. Purchase itself is a counting double.
// The YYC effects of learning a skill must be verified inside Forager.
void TestSkillBrowser(yyc::CInstance* first) {
    using namespace coop::couch_skills;
    auto* previous=fake::host;
    fake::host=first;
    Page p,q;
    constexpr unsigned a=XINPUT_GAMEPAD_A, right=XINPUT_GAMEPAD_DPAD_RIGHT;
    auto steps=[&](Page& page,int owner,unsigned buttons,int frames=1,bool edge=true,bool connected=true) {
        couch_input::Pad report{};
        report.connected=connected;
        report.down=buttons;
        report.pressed=edge?buttons:0;
        for(int i=0;i<frames;++i) {
            Step(page,first,owner,report);
            report.pressed=0;
        }
    };
    auto fresh=[&]() {
        fake::skillCalls=fake::skillOwner=fake::purchases=0;
        fake::points=2;
        fake::tree.fill(-1);
        for(int i:{0,16,32,48}) fake::tree[i]=1;
        Open(p,first);
        Open(q,first);
        CHECK(p.tree.valid && q.tree.valid && p.tree.points==2 && !q.charge);
    };
    for(int i=0;i<64;++i) CHECK(SkillAt(Column(i),Row(i))==i);
    CHECK(SkillAt(0,0)==15 && SkillAt(7,7)==63 && SkillAt(3,3)==0 && SkillAt(4,4)==48);
    CHECK(SkillAt(-1,1)==-1 && SkillAt(8,3)==-1 && SkillAt(1,-1)==-1 && SkillAt(3,8)==-1);
    fresh();
    fake::tree[17]=0;
    steps(p,1,right,100);steps(q,2,XINPUT_GAMEPAD_DPAD_UP,100);
    CHECK(p.skill==16 && q.skill==0 && !fake::skillCalls);
    Open(q,first,19);
    CHECK(q.skill==16);
    fake::tree[17]=1; // a teammate just revealed the adjacent node
    steps(p,1,0);steps(p,1,right);
    CHECK(p.skill==17 && q.skill==16 && !fake::skillCalls);
    CHECK(Field(R"({"skillName1":"short","skillName10":"long"})","skillName1")=="short");
    CHECK(Field(R"({"skillName1":17})","skillName1").empty());
    const auto wrapped=Wrap("U alpha*beta**U gamma");
    CHECK(wrapped.size()==2 && wrapped[0]=="- alpha beta" && wrapped[1]=="- gamma");
    puts("PASS independent skill cursors stop at unrevealed nodes and see newly revealed ones");

    std::array<Copy,64> labels{};
    labels[0]={"revealed skill",Wrap("U first**U second**U third**U fourth**U fifth**U sixth**U seventh")};
    labels[1]={"future skill",{"future benefit"}};
    const auto rendered=[&](const Page& page) {
        std::vector<std::string> lines;
        Draw(page,1,0,0,1,0,[](double,double,int){},
            [&](double,double y,const std::string& line,double scale,int,int=coop::gui::kAlignLeft) {
                CHECK(y>=0 && y<414 && scale>0);
                lines.push_back(line);
            },labels);
        return lines;
    };
    const auto shows=[](const auto& lines,const std::string& line) {
        return std::find(lines.begin(),lines.end(),line)!=lines.end();
    };
    for(int state:{-1,0,1,2}) {
        auto page=p;
        page.skill=1; // stale bookmark can outlive a temporarily unavailable tree
        page.tree.states[1]=state;
        const auto lines=rendered(page);
        CHECK(shows(lines,"future skill")==bool(state>0));
        CHECK(shows(lines,"future benefit")==bool(state>0));
        CHECK(page.drawn==bool(state>0));
    }
    fresh();
    auto invalid=p;
    invalid.tree.valid=false;
    CHECK(!shows(rendered(invalid),"revealed skill") && !invalid.drawn);
    auto unknownRoot=p;
    unknownRoot.tree.states[0]=-1;
    unknownRoot.tree.states[1]=1;
    unknownRoot.skill=1;
    CHECK(!shows(rendered(unknownRoot),"revealed skill  0 / 16"));
    const auto visible=rendered(p);
    CHECK(shows(visible,"revealed skill"));
    for(const auto& line:labels[0].lines) CHECK(shows(visible,line));
    CHECK(labels[0].lines.size()==7);
    puts("PASS hidden skill names and benefits stay hidden, and revealed cards keep all description lines");

    fresh();
    for(int n:{0,63,513}) {fake::skillCount=n;CHECK(!Read(first).valid);}
    fake::skillCount=64;
    fake::missingSkills=true;CHECK(!Read(first).valid);fake::missingSkills=false;
    fake::tree[63]=17;Open(p,first);steps(p,1,a,90);
    CHECK(!p.tree.valid && !p.charge && !fake::skillCalls);
    fake::tree[63]=-1;fake::points=-1;CHECK(!Read(first).valid);
    fake::points=0;Open(p,first);steps(p,1,a,90);CHECK(!p.charge && !fake::skillCalls);
    fake::points=2;
    fake::tree.fill(-1);
    for(int state:{-1,0,2}) {
        fake::tree[0]=state;Open(p,first);steps(p,1,a,90);
        CHECK(!p.charge && !fake::skillCalls && fake::points==2);
    }
    puts("PASS missing, truncated and invalid trees, locked and learned skills, unavailable or empty points");

    fresh();
    steps(q,2,a,29);++fake::epoch;steps(q,2,a,65,false);
    CHECK(!q.charge && q.release && !fake::skillCalls);
    steps(q,2,0);steps(q,2,a,35);q.device=99;steps(q,2,a,66,false);
    CHECK(!q.charge && q.release && !fake::skillCalls);
    puts("PASS shared skill holds cancel across a focus loss or controller reassignment");
    for(int owner:{1,2}) for(int fault:{0,1,2}) {
        fresh();
        steps(q,owner,a,59);
        couch_input::Pad final{};final.connected=true;final.down=a;
        if(fault==0) final.rx=1.f;
        if(fault==1) final.y=.5f;
        if(fault==2) {
            coop::home::requireDecisionDraw=true;
            coop::home::previousDecisions[owner-1]={"learn "+DisplayName(q.skill),59,kHold,GetTickCount64()};
            q.drawn=false;
        }
        Step(q,first,owner,final);
        coop::home::requireDecisionDraw=false;
        CHECK(q.release && !q.charge && fake::skillCalls==0);
    }
    puts("PASS shared skill purchase requires both sticks neutral and the owner's preceding panel");
    fresh();
    steps(q,2,0);steps(q,2,a,59);CHECK(q.charge==59 && !fake::skillCalls);
    steps(q,2,0);steps(q,2,a,34);steps(q,2,a|right);
    CHECK(q.skill==16 && !q.charge && q.release);
    steps(q,2,a,80,false);CHECK(!fake::skillCalls);
    steps(q,2,0);steps(q,2,a,35);steps(q,2,0,1,false,false);
    steps(q,2,a,90,false);CHECK(!q.charge && !fake::skillCalls);
    steps(q,2,0);steps(q,2,a,59);CHECK(q.charge==59 && !fake::skillCalls);
    steps(q,2,a,1,false);CHECK(!q.charge && q.release && q.tree.states[16]==2 && q.tree.points==1);
    steps(q,2,a,150,false);
    CHECK(fake::skillCalls==1 && fake::skillOwner==2 && fake::purchases==1 && fake::points==1);
    puts("PASS skill purchase on step 60 only, release, movement and disconnect interrupt the hold without repeating");

    for(bool priceChanged:{false,true}) {
        fresh();steps(p,1,a,59);
        if(priceChanged) --fake::points;
        else fake::tree[63]=1;
        steps(p,1,a,1,false);
        CHECK(!fake::skillCalls && !p.charge && p.release && p.notice);
        steps(p,1,a,100,false);CHECK(!fake::skillCalls);
        steps(p,1,0);steps(p,1,a,60);
        CHECK(fake::skillCalls==1 && fake::skillOwner==1 && fake::tree[0]==2);
    }
    puts("PASS changed points or another unlock on step 60 cancels purchase until release and re-confirmation");

    for(int lead:{1,2}) for(bool same:{false,true}) {
        fresh();fake::points=1;
        Open(p,first);Open(q,first,same?0:16);
        steps(p,1,a,59);steps(q,2,a,59);
        steps(lead==1?p:q,lead,a,1,false);
        steps(lead==1?q:p,3-lead,a,1,false);
        CHECK(fake::points==0 && fake::skillCalls==1 && fake::purchases==1 && fake::skillOwner==lead);
        CHECK(p.tree.states==q.tree.states && !p.charge && !q.charge);
        CHECK((lead==1?q:p).notice && fake::tree[lead==1 || same?0:16]==2);
    }
    puts("PASS simultaneous skill attempts in either order spend one shared point once on identical or different targets");

    fresh();fake::rejectSkill=true;
    steps(q,2,a,150);
    CHECK(q.fallback && q.release && !fake::purchases && fake::points==2 && fake::skillCalls==1);
    fake::rejectSkill=false;steps(q,2,a,60,false);CHECK(!fake::purchases);
    steps(q,2,0);steps(q,2,a,60);
    CHECK(!q.fallback && fake::purchases==1 && fake::points==1);
    puts("PASS rejected native skill attempt preserves points, offers fallback and waits for a new hold");
    fake::host=previous;
    fake::tree={};fake::points=2;
    fake::skillCalls=fake::skillOwner=fake::purchases=0;
}

int main() {
    coop::home::requireDecisionDraw=false; // No GUI in this fixture. flow.cpp tests live holds.
    std::setvbuf(stdout,nullptr,_IONBF,0);
    using namespace coop::couch_items;
    using fake::grid;
    yyc::CInstance first;
    TestSkillBrowser(&first);
    fake::host=&first;
    auto& share=coop::home::Data().items;
    auto press=[&](unsigned button) {
        couch_input::Pad pad{};
        pad.connected=true;pad.down=pad.pressed=button;
        return BagStep(&first,pad,1);
    };
    grid[0]={0,7};
    grid[12]={54,2};
    grid[39]={0,2};
    Pickup(nullptr,&first,[](auto*,auto*) { ++fake::callbacks; fake::grid[0].amount+=3; });
    CHECK(fake::callbacks==1 && share.size()==1 && share.at(0)==3 && fake::dirty>0);
    Pickup(nullptr,&first,[](auto*,auto*) { ++fake::callbacks; });
    CHECK(fake::callbacks==2 && share.at(0)==3);
    CHECK(press(XINPUT_GAMEPAD_DPAD_UP) && BagOpen());
    press(XINPUT_GAMEPAD_DPAD_LEFT); CHECK(share.at(0)==2);
    press(XINPUT_GAMEPAD_DPAD_RIGHT); CHECK(share.at(0)==3);
    press(XINPUT_GAMEPAD_A); CHECK(share.at(0)==12);
    press(XINPUT_GAMEPAD_DPAD_RIGHT); CHECK(share.at(0)==12);
    press(XINPUT_GAMEPAD_X); CHECK(share.empty());
    CHECK(grid[0].amount==10 && grid[39].amount==2);
    std::puts("PASS pickup deltas, duplicate stacks, transfer bounds and conservation");

    press(XINPUT_GAMEPAD_DPAD_DOWN);
    grid[1]={3,17}; // P1 added a stack before the selected one.
    press(XINPUT_GAMEPAD_A); CHECK(share.at(54)==2 && share.size()==1);
    grid[12].amount=1; // P1 spent a unit at a station.
    press(0); CHECK(share.at(54)==1);
    grid[12]={};
    press(XINPUT_GAMEPAD_A); CHECK(share.empty()); // No accidental transfer on removal.
    press(XINPUT_GAMEPAD_B); CHECK(!BagOpen());
    std::puts("PASS selection stability and simulated crafting reconciliation");

    grid[12]={54,2};
    CHECK(!Eat(&first) && grid[12].amount==2);
    share[54]=1;
    fake::rejectRemoval=true;
    CHECK(!Eat(&first) && grid[12].amount==2 && share.at(54)==1);
    fake::rejectRemoval=false;
    CHECK(Eat(&first) && grid[12].amount==1 && share.empty());
    grid[19]={84,1};
    CHECK(!ConsumeArrow(&first));
    coop::home::Config().bags=0;
    CHECK(ConsumeArrow(&first) && grid[19].amount==0 && !ConsumeArrow(&first));
    Pickup(nullptr,&first,[](auto*,auto*) { ++fake::callbacks; fake::grid[0].amount+=3; });
    CHECK(fake::callbacks==3 && share.empty());
    std::puts("PASS simulated consume success and failure, arrows and shared mode");

    share[54]=500;
    share[71]=3;
    press(0); CHECK(share.at(54)==1 && share.size()==1);
    fake::available=false;
    press(XINPUT_GAMEPAD_DPAD_UP);
    CHECK(!BagOpen() && !fake::notice.empty() && share.at(54)==1);
    fake::available=true;
    fake::height=1;
    press(XINPUT_GAMEPAD_DPAD_UP); CHECK(!BagOpen() && share.at(54)==1);
    std::puts("PASS stale metadata clamp, missing grid and invalid dimensions");
    namespace craft=coop::couch_craft;
    yyc::CInstance second;
    fake::guest=&second;
    couch_input::Pad pad{};
    pad.connected=true;
    fake::job=23;
    CHECK(!craft::Open(&first,&yyc::furnace) && !BagOpen());
    fake::job=-4;
    CHECK(craft::Open(&first,&yyc::furnace) && BagOpen());
    fake::stationX=100;
    craft::Step(&first,&second,pad);
    CHECK(!BagOpen());
    fake::stationX=5;
    CHECK(craft::Open(&first,&yyc::furnace));
    fake::job=24; // P1 began working at this station.
    craft::Step(&first,&second,pad);
    CHECK(!BagOpen() && fake::job==24);
    fake::job=-4;
    CHECK(craft::Open(&first,&yyc::furnace));
    pad.pressed=XINPUT_GAMEPAD_B;
    craft::Step(&first,&second,pad);
    CHECK(!BagOpen() && fake::job==-4);
    std::puts("PASS furnace ownership, distance and cancellation");
    grid[0]={0,4}; grid[39]={}; grid[1]={1,6}; grid[2]={4,2};
    pad.pressed=XINPUT_GAMEPAD_A;
    CHECK(craft::Open(&first,&yyc::furnace));
    craft::Step(&first,&second,pad);
    CHECK(!BagOpen() && fake::job==4 && fake::runs==1 && grid[0].amount==2);
    CHECK(fake::duration==300 && fake::original==4);
    fake::job=-4; fake::runs=0; fake::rejectId=4;
    CHECK(craft::Open(&first,&yyc::furnace));
    pad.pressed=XINPUT_GAMEPAD_DPAD_DOWN;
    craft::Step(&first,&second,pad);
    pad.pressed=XINPUT_GAMEPAD_A;
    craft::Step(&first,&second,pad);
    CHECK(fake::job==-4 && grid[1].amount==6 && grid[2].amount==2);
    fake::rejectId=-1;
    CHECK(craft::Open(&first,&yyc::furnace));
    pad.pressed=XINPUT_GAMEPAD_DPAD_DOWN;
    craft::Step(&first,&second,pad);
    pad.pressed=XINPUT_GAMEPAD_A;
    craft::Step(&first,&second,pad);
    CHECK(fake::job==23 && fake::runs==1 && grid[1].amount==4 && grid[2].amount==1);
    std::puts("PASS furnace single/multi ingredient payment, queue and rollback");
    fake::job=-4; fake::runs=0;
    fake::locked=true;
    CHECK(!craft::Open(&first,&yyc::furnace) && !BagOpen());
    fake::locked=false;
    CHECK(craft::Open(&first,&yyc::furnace));
    CHECK(craft::panel.recipes[craft::panel.row].item==23 && craft::panel.quantity==1);
    pad.pressed=XINPUT_GAMEPAD_DPAD_UP;
    craft::Step(&first,&second,pad);
    CHECK(craft::panel.recipes[craft::panel.row].item==4);
    pad.pressed=XINPUT_GAMEPAD_A;
    grid[0].amount=1; // One wood left when the player confirms.
    craft::Step(&first,&second,pad);
    CHECK(BagOpen() && grid[0].amount==1 && fake::job==-4);
    grid[0].amount=2;
    fake::failQueue=true;
    craft::Step(&first,&second,pad);
    CHECK(!BagOpen() && grid[0].amount==2 && fake::job==-4 && fake::runs==0);
    CHECK(fake::original==23 && fake::duration==300);
    std::puts("PASS recipe locks, revalidation and queue write failure rollback");

    auto action=[&](unsigned button) {
        pad.pressed=button;
        craft::Step(&first,&second,pad);
    };
    constexpr unsigned right=XINPUT_GAMEPAD_DPAD_RIGHT, left=XINPUT_GAMEPAD_DPAD_LEFT;
    constexpr unsigned confirm=XINPUT_GAMEPAD_A, down=XINPUT_GAMEPAD_DPAD_DOWN;
    fake::failQueue=false;
    grid[0]={0,60}; grid[1]={1,30}; grid[2]={4,4};
    CHECK(craft::Open(&first,&yyc::furnace));
    CHECK(craft::panel.recipes[craft::panel.row].item==23); // failed queue didn't replace the last recipe
    action(XINPUT_GAMEPAD_DPAD_UP);
    for (int i=0;i<15;++i) action(right);
    CHECK(craft::panel.quantity==10);
    action(left); CHECK(craft::panel.quantity==9);
    action(down); CHECK(craft::panel.quantity==1);
    for (int i=0;i<5;++i) action(right);
    CHECK(craft::panel.quantity==4);
    action(left);
    action(confirm);
    CHECK(fake::job==23 && fake::runs==3 && fake::duration==300);
    CHECK(grid[1].amount==24 && grid[2].amount==1);
    std::puts("PASS quantity bounds, recipe reset, batch queue and multiplied charges");

    fake::job=-4; fake::runs=0; fake::craftLimit=3;
    CHECK(craft::Open(&first,&yyc::furnace));
    CHECK(craft::panel.recipes[craft::panel.row].item==23 && craft::panel.quantity==1);
    action(XINPUT_GAMEPAD_DPAD_UP);
    for (int i=0;i<7;++i) action(right);
    CHECK(craft::panel.quantity==3);
    grid[0].amount=4;
    action(confirm);
    CHECK(BagOpen() && craft::panel.quantity==2 && fake::runs==0 && grid[0].amount==4);
    action(confirm);
    CHECK(fake::job==4 && fake::runs==2 && grid[0].amount==0);
    std::puts("PASS native craft cap and insufficient batch requires fresh confirmation");

    fake::job=-4; fake::runs=0;
    grid[2].amount=10;
    for (int failure=0;failure<2;++failure) {
        fake::failQueue=(failure==1);
        fake::rejectId=(failure==0)?4:-1;
        CHECK(craft::Open(&first,&yyc::furnace));
        action(down); action(right); action(right); action(confirm);
        CHECK(!BagOpen() && fake::job==-4 && fake::runs==0);
        CHECK(grid[1].amount==24 && grid[2].amount==10);
        CHECK(fake::notice=="craft unavailable");
    }
    std::puts("PASS full batch refund after second debit or queue write failure");

    // Both owners dispatch in sequence on the same game thread. No threads
    // or fake menu pause: a spend between callbacks must be visible immediately.
    constexpr unsigned up=XINPUT_GAMEPAD_DPAD_UP, cancel=XINPUT_GAMEPAD_B,
                       give=XINPUT_GAMEPAD_X, full=XINPUT_GAMEPAD_Y;
    auto inventory=[&](int owner,unsigned button) {
        couch_input::Pad input{};
        input.connected=true;
        input.pressed=input.down=button;
        return BagStep(&first,input,1,owner);
    };
    auto craftPress=[&](int owner,unsigned button) {
        couch_input::Pad input{};
        input.connected=true;
        input.pressed=input.down=button;
        return craft::Step(&first,&second,input,owner);
    };
    auto preview=[&](int owner) {
        CHECK(craft::Open(&first,&yyc::furnace,owner));
        CHECK(craft::Active(owner) && BagOpen(owner));
    };
    auto drawBoth=[&]() {
        for (bool stacked : {false,true}) {
            for (int owner : {1,2}) {
                fake::labels=0;
                DrawBag(&first,stacked,owner);
                CHECK(fake::labels>0);
                if (stacked) CHECK((fake::firstY<360)==(owner==1));
                else CHECK((fake::firstX<640)==(owner==1));
            }
        }
    };
    auto reset=[&]() {
        CloseBag(1); CloseBag(2);
        craft::Reset(); // Separate fixture worlds do not inherit another test's last recipe.
        coop::home::Config().bags=1;
        fake::height=2; fake::available=true;
        fake::job=-4; fake::runs=0; fake::duration=0; fake::original=-4;
        fake::craftLimit=99; fake::failQueue=false; fake::rejectId=-1;
        fake::stationX=5; fake::debits=0;
        share.clear(); grid={};
        grid[0]={0,12}; grid[1]={1,10}; grid[2]={4,6};
    };
    reset();
    const int events=fake::callbacks;
    CHECK(inventory(1,up) && inventory(2,up));
    CHECK(BagOpen(1) && BagOpen(2));
    drawBoth();
    inventory(2,down); // P2 selects stone while P1 stays on wood.
    inventory(1,give); inventory(2,confirm);
    CHECK(share.size()==2 && share.at(0)==12 && share.at(1)==10);
    inventory(1,right); inventory(2,left);
    CHECK(share.at(0)==11 && share.at(1)==9);
    inventory(1,left); inventory(2,right);
    CHECK(share.at(0)==12 && share.at(1)==10);
    inventory(1,confirm); inventory(2,give);
    CHECK(share.empty() && grid[0].amount==12 && grid[1].amount==10 && !fake::debits);
    inventory(2,cancel); CHECK(BagOpen(1) && !BagOpen(2));
    inventory(2,up); inventory(1,cancel); CHECK(!BagOpen(1) && BagOpen(2));
    inventory(1,cancel); CHECK(BagOpen(1) && BagOpen(2)); // P1's normal B shortcut
    CHECK(fake::callbacks==events);
    std::puts("PASS concurrent player packs, independent focus, transfer directions and close");

    // Two pads act on the same displayed split. The first update wins and
    // the second must wait for a fresh edge on the updated allocation.
    for (int i=0;i<18;++i) {
        inventory(1,left); inventory(2,right);
        CHECK(share.at(0)==(std::min)(12,i+1) && grid[0].amount==12);
    }
    grid[0].amount=5;
    inventory(2,0); inventory(1,0);
    CHECK(share.at(0)==5);
    for (int i=0;i<5;++i) {
        inventory(2,left); inventory(1,right);
        CHECK(Amount(share,0)==4-i);
    }
    CHECK(share.empty() && grid[0].amount==5 && !fake::debits);
    coop::home::Config().bags=0;
    inventory(1,give); inventory(2,confirm);
    CHECK(share.empty() && BagOpen(1) && BagOpen(2));
    fake::available=false;
    inventory(1,0); CHECK(!BagOpen(1) && BagOpen(2));
    inventory(2,0); CHECK(!BagOpen(2));
    std::puts("PASS same-stack clamps, shared mode and per-owner invalidation");

    reset();
    inventory(1,up); inventory(2,up);
    inventory(2,couch_input::kLT);
    inventory(2,confirm);
    CHECK(share.empty());
    inventory(1,give);
    inventory(2,give); // row first appeared this frame
    CHECK(share.at(0)==12);
    inventory(1,couch_input::kLT);
    inventory(1,give); // P1 sees only stone and coal
    CHECK(share.at(1)==10 && share.at(0)==12);
    inventory(1,give); // stone disappeared, ignore action on replacement
    CHECK(!share.count(4));
    inventory(2,couch_input::kLT);
    inventory(2,confirm);
    CHECK(share.size()==3 && share.at(4)==6 && !fake::debits);
    std::puts("PASS independent pack filters preserve hidden shares and guard stale and newly appearing rows");

    reset();
    inventory(1,up); inventory(2,up);
    for (int n : {1,2,3,7,1000000000}) {
        grid[0].amount=n;
        for(int owner : {1,2}) {
            inventory(owner,0); // present the new stack before taking it
            inventory(owner,confirm);
            inventory(3-owner,0);
            inventory(3-owner,couch_input::kRT);
            inventory(owner,couch_input::kRT);
            CHECK(share[0]==n/2+(owner==2?n%2:0) && grid[0].amount==n);
        }
    }
    CHECK(!fake::debits);
    std::puts("PASS even split is stable for both owners, odd amounts and maximum stacks");

    reset();
    inventory(1,up); inventory(2,up);
    constexpr unsigned toolsButton=XINPUT_GAMEPAD_LEFT_THUMB;
    inventory(1,toolsButton);inventory(2,toolsButton);
    inventory(1,down); inventory(2,up);
    inventory(1,confirm); inventory(2,confirm);
    CHECK(fake::selected==1 && coop::home::Data().tool==126 && share.empty());
    fake::toolbar[2]=129; // changed after display, before confirmation
    inventory(2,confirm);
    CHECK(coop::home::Data().tool==126);
    inventory(2,up); inventory(2,confirm);
    CHECK(coop::home::Data().tool==129);
    fake::toolbar[1]=-4;
    inventory(1,confirm);
    CHECK(fake::selected==1);
    inventory(1,cancel);CHECK(BagOpen(1));
    inventory(1,cancel);CHECK(!BagOpen(1) && BagOpen(2));
    fake::toolbar={114,121,126,-4};fake::selected=0;
    std::puts("PASS separate tool selections, upgraded and missing rows, B to backpack");
    auto& diner=coop::home::Data();
    diner.hp=2;diner.energy=100;
    grid[3]={54,2};
    inventory(2,give);
    CHECK(diner.hp==2 && !fake::debits);
    share[54]=2;
    inventory(2,give);
    CHECK(diner.hp==3 && diner.energy==100 && fake::debits==1 && share.at(54)==1);
    inventory(2,give);
    CHECK(fake::debits==1 && share.at(54)==1);
    diner.tool=0;
    std::puts("PASS P2 meal works at low health and full energy, refuses unowned or unnecessary food");
    reset();
    grid[3]={54,5};grid[4]={82,2};grid[5]={84,5};
    diner.hp=1;diner.energy=40;
    for(int who : {1,2}) {inventory(who,up);inventory(who,toolsButton);inventory(who,left);}
    CHECK(BookmarkBag(1).supplies && BookmarkBag(2).supply==54);
    inventory(1,down);inventory(2,down);
    inventory(1,give);inventory(2,confirm);
    CHECK(share.at(82)==1 && !fake::debits && diner.hp==1);
    inventory(2,confirm);
    CHECK(grid[4].amount==1 && grid[3].amount==5 && !share.count(82));
    CHECK(fake::debits==1 && diner.hp==2 && diner.energy==70);
    inventory(2,confirm);
    CHECK(fake::debits==1 && diner.hp==2 && diner.energy==70);
    std::puts("PASS directed supply gift and stale press rejection, eating only the requested item");
    inventory(1,down);inventory(2,down);inventory(2,couch_input::kRT);
    CHECK(share.at(84)==2 && BookmarkBag(2).supply==84);
    inventory(2,confirm);
    CHECK(fake::debits==1 && grid[5].amount==5);
    inventory(2,give);
    CHECK(share.at(84)==1 && grid[5].amount==5);
    auto saved=BookmarkBag(2);CloseBag(2);
    CHECK(ResumeBag(&first,2,saved) && BookmarkBag(2).supply==84);
    inventory(2,cancel);CHECK(BookmarkBag(2).tools && !BookmarkBag(2).supplies);
    diner.hp=3;diner.energy=100;
    std::puts("PASS ammo split and give, cannot eat arrows, interrupted supplies reopen at same selection");

    reset();
    grid[3]={54,5};grid[4]={84,3};share[54]=4;
    fake::host=&first;
    fake::hostHp=2;fake::hostEnergy=45;
    inventory(1,up);inventory(1,toolsButton);inventory(1,left);
    inventory(1,couch_input::kLT);
    CHECK(fake::debits==1 && grid[3].amount==4 && share.at(54)==4 && fake::hostHp==3 && fake::hostEnergy==75);
    inventory(1,couch_input::kLT);
    CHECK(fake::debits==1 && fake::hostEnergy==75 && diner.energy==100);
    inventory(1,down);inventory(1,couch_input::kLT);
    CHECK(fake::debits==1 && grid[4].amount==3);
    inventory(1,cancel);inventory(1,give);
    CHECK(fake::debits==1 && fake::hostEnergy==75);
    share[54]=3;
    inventory(1,give);inventory(1,give);
    CHECK(fake::debits==2 && grid[3].amount==3 && share.at(54)==3 && fake::hostEnergy==100);
    std::puts("PASS P1 eats only their portion from private supplies and tools, capped at maximum energy");
    fake::namedEnergy=false;
    coop::home::Config().bags=0;
    inventory(1,give);
    CHECK(fake::debits==2 && fake::hostHp==3);
    fake::hostHp=1;fake::hostEnergy=62;fake::fallen=true;
    inventory(1,give);
    CHECK(fake::debits==2 && fake::hostHp==1);
    fake::fallen=false;fake::rejectRemoval=true;
    inventory(1,give);
    CHECK(fake::debits==3 && fake::hostHp==1 && grid[3].amount==3);
    fake::rejectRemoval=false;
    inventory(1,give);
    CHECK(fake::debits==4 && fake::hostHp==2 && fake::hostEnergy==62 && grid[3].amount==2);
    fake::namedEnergy=true;fake::hostHp=3;fake::hostEnergy=100;
    std::puts("PASS no host meal for downed or full players, no benefits on payment failure, missing energy support is hearts only");

    reset();
    fake::mealHp=0;fake::mealEnergy=5;
    grid[3]={54,5};share[54]=3;
    diner.hp=1;diner.energy=100;
    CHECK(std::string(Meal(&first))=="energy full   need healing food" && !fake::debits && diner.hp==1);
    fake::hostHp=2;
    CHECK(std::string(HostMeal(&first))=="energy full   need healing food" && !fake::debits);
    diner.energy=10;
    Meal(&first);CHECK(diner.energy==15 && diner.hp==1 && share.at(54)==2);
    fake::hostHp=2;fake::hostEnergy=20;
    HostMeal(&first);CHECK(fake::hostEnergy==25 && fake::hostHp==2 && !fake::mealXp);
    std::puts("PASS berry-sized effects use live rows, skip useless healing and affect only the intended player");
    fake::tree[45]=2;
    Meal(&first);CHECK(diner.energy==21 && diner.hp==1 && fake::mealXp==2);
    fake::mealHp=2;fake::mealEnergy=35;
    HostMeal(&first);CHECK(fake::hostEnergy==67 && fake::hostHp==3 && fake::mealXp==16);
    fake::rejectRemoval=true;
    Meal(&first);CHECK(diner.energy==21 && diner.hp==1 && fake::mealXp==16 && share.at(54)==1);
    fake::rejectRemoval=false;
    fake::tree[45]=0;fake::mealXp=0;
    std::puts("PASS Gluttony applies to both private meal routes and awards team XP exactly once after payment");
    MealEffect effect;
    for(int id:{0,53,61,63,84,85,89,90,96,200}) CHECK(!Food(&first,id));
    for(int id:{78,79,80,81}) CHECK(Food(&first,id,&effect) && effect.rare && effect.ConfirmTwice());
    CHECK(Food(&first,88,&effect) && !effect.ConfirmTwice());
    for(int id:{54,57,58,59,60,62,65,66,67,68,70,71,72,73,74,75,76,77,82,83}) CHECK(Food(&first,id));
    fake::invalidMeal=true;CHECK(!Food(&first,55));
    fake::invalidMeal=false;fake::mealEnergy=-1;CHECK(!Food(&first,55));
    fake::mealEnergy=0;fake::mealHp=0;CHECK(!Food(&first,55));
    fake::mealEnergy=12;fake::mealHp=1;
    std::puts("PASS expanded provisions use validated nutrition fields and preserve special items and rare finds");
    reset();grid={};grid[0]={31,3};share[31]=3;
    CHECK(!Food(&first,31));fake::tree[42]=2;
    CHECK(Food(&first,31,&effect) && effect.mineral);
    Meal(&first);CHECK(!fake::debits);
    inventory(2,up);inventory(2,toolsButton);inventory(2,left);
    inventory(2,confirm);CHECK(!fake::debits);
    inventory(2,couch_input::kLT);CHECK(!fake::debits);
    grid[0].amount=2;inventory(2,couch_input::kLT);CHECK(!fake::debits);
    inventory(2,couch_input::kLT);CHECK(!fake::debits);
    inventory(2,couch_input::kLT);CHECK(fake::debits==1 && share.at(31)==1 && grid[0].amount==1);
    fake::tree[42]=0;
    std::puts("PASS Calciverous requires both a valid game effect and two deliberate LT presses on unchanged stock");
    reset();grid={};grid[0]={79,2};share[79]=2;
    diner.hp=1;diner.energy=20;fake::mealEnergy=250;fake::mealHp=5;
    Meal(&first);CHECK(!fake::debits);
    inventory(2,up);inventory(2,toolsButton);inventory(2,left);
    inventory(2,confirm);CHECK(!fake::debits);
    inventory(2,couch_input::kLT);CHECK(!fake::debits);
    inventory(2,couch_input::kLT);CHECK(fake::debits==1 && grid[0].amount==1 && diner.hp==3);
    std::puts("PASS rare food needs two deliberate LT presses and is never a quick meal");
    reset();grid[3]={63,2};fake::mealEnergy=90;fake::mealHp=3;
    diner.hp=0;diner.energy=15;
    CHECK(!TryFairy(&first) && !fake::debits);
    share[63]=2;fake::rejectRemoval=true;
    CHECK(!TryFairy(&first) && diner.hp==0 && share.at(63)==2);
    fake::rejectRemoval=false;fake::nestedFairy=true;
    CHECK(TryFairy(&first) && diner.hp==3 && diner.energy==100 && share.at(63)==1);
    CHECK(!TryFairy(&first) && grid[3].amount==1 && fake::debits==2);
    fake::nestedFairy=false;
    std::puts("PASS a fatal P2 hit uses exactly one owned bottled fairy, guarding recursive and failed payments");
    diner.hp=0;diner.energy=0;share.clear();coop::home::Config().bags=0;
    CHECK(TryFairy(&first) && diner.hp==3 && diner.energy==90 && grid[3].amount==0 && !fake::mealXp);
    CHECK(!TryFairy(nullptr));
    diner.energy=100;fake::mealEnergy=30;fake::mealHp=1;fake::hostHp=3;fake::hostEnergy=100;
    std::puts("PASS the shared inventory fairy restores a downed partner without creating inventory or XP");
    reset();grid[5]={54,2};grid[6]={82,1};
    fake::namedEnergy=false;fake::directEnergy=true;fake::hostEnergy=31;fake::hostLimit=50;
    HostMeal(&first);CHECK(fake::hostEnergy==50 && fake::debits==1 && grid[5].amount==1);
    fake::namedEnergy=true;fake::directEnergy=false;fake::hostEnergy=fake::hostLimit=100;
    diner.hp=1;diner.energy=99;share[54]=share[82]=1;
    Meal(&first);CHECK(diner.energy==100 && diner.hp==2 && !share.count(82) && share[54]==1);
    std::puts("PASS direct energy fields cap at native maximum and emergency meals prioritize heart restoration");
    grid[6].amount=2;diner.hp=3;
    inventory(2,up);inventory(2,toolsButton);inventory(2,left);
    couch_input::Pad mealPad{};mealPad.connected=true;mealPad.y=.8f;
    BagStep(&first,mealPad,0,2);CHECK(BookmarkBag(2).supply==82);
    BagStep(&first,mealPad,0,2);CHECK(BookmarkBag(2).supply==82);
    mealPad.y=-.8f;BagStep(&first,mealPad,0,2);CHECK(BookmarkBag(2).supply==54 && fake::debits==2);
    std::puts("PASS supplies use the left stick for navigation without repeating transfers or meals");

    reset();
    inventory(1,up); inventory(2,up);
    inventory(2,down);
    inventory(1,left); inventory(2,right);
    auto holdTransfer=[&](int owner,unsigned direction,int ticks) {
        couch_input::Pad held{};
        held.connected=true; held.down=direction;
        for(int i=0;i<ticks;++i) CHECK(BagStep(&first,held,i,owner));
    };
    holdTransfer(1,left,21); holdTransfer(2,right,21);
    CHECK(share.at(0)==1 && share.at(1)==1);
    holdTransfer(1,left,6); holdTransfer(2,right,1);
    CHECK(share.at(0)==3 && share.at(1)==2);
    grid[0]={};grid[1]={};
    holdTransfer(1,left,60); holdTransfer(2,right,60);
    CHECK(share.empty());
    inventory(2,right);
    holdTransfer(2,right,90);
    CHECK(share.at(4)==6);
    grid[2].amount=18;
    holdTransfer(2,right,60);
    CHECK(share.at(4)==6 && !fake::debits);
    std::puts("PASS held transfers repeat separately and stop at stack removal or exhaustion");

    for(int owner : {1,2}) {
        reset();
        for(int i=0;i<12;++i) {grid[i]={i,10};share[i]=3;}
        inventory(owner,up);
        const auto initial=share;
        inventory(owner,down|give);
        CHECK(BookmarkBag(owner).item==1 && share==initial);
        inventory(owner,XINPUT_GAMEPAD_RIGHT_SHOULDER|confirm);
        CHECK(BookmarkBag(owner).item==9 && share==initial);
        inventory(owner,XINPUT_GAMEPAD_LEFT_SHOULDER|couch_input::kRT);
        CHECK(BookmarkBag(owner).item==1 && share==initial);
        inventory(owner,down|right);
        holdTransfer(owner,right,45);
        CHECK(BookmarkBag(owner).item==2 && share==initial);
        inventory(owner,confirm|give);inventory(owner,left|couch_input::kRT);
        CHECK(share==initial && !fake::debits);
        couch_input::Pad stickPad{};
        stickPad.connected=true;stickPad.x=.9f;
        for(int frameNo=1;frameNo<=21;++frameNo) {
            stickPad.down=stickPad.pressed=frameNo==1?give:frameNo==21?couch_input::kRT:0;
            BagStep(&first,stickPad,frameNo,owner);
        }
        CHECK(BookmarkBag(owner).item==4 && share==initial);
        inventory(owner,0);inventory(owner,confirm);
        CHECK(Amount(share,4)==(owner==1?0:10));
        CHECK(grid[4].amount==10 && !fake::debits);
    }
    std::puts("PASS navigation wins over transfers on D-pad, page, diagonal, stick start and stick repeat for both players");

    for(int owner : {1,2}) {
        reset();share[0]=4;
        inventory(owner,up);inventory(3-owner,up);
        grid[0].amount=14;
        inventory(owner,give);
        CHECK(share.at(0)==4);
        inventory(3-owner,0);inventory(3-owner,confirm);
        inventory(owner,confirm);
        CHECK(Amount(share,0)==(owner==1?14:0));
        inventory(owner,right);
        CHECK(Amount(share,0)==(owner==1?13:1));
        ++grid[0].amount;
        holdTransfer(owner,right,45);
        CHECK(Amount(share,0)==(owner==1?13:1) && !fake::debits);
        inventory(owner,0);inventory(owner,couch_input::kRT);
        CHECK(Amount(share,0)==(owner==1?8:7) && grid[0].amount==15);
    }
    std::puts("PASS changed totals or shares reject stale bulk actions, disarm repeats and allow a fresh split");

    for(int owner : {1,2}) {
        reset();share[0]=4;
        inventory(owner,up);inventory(owner,right);
        const auto after=share;
        holdTransfer(owner,right,21);++fake::epoch;
        holdTransfer(owner,right,45);
        couch_input::Pad offline{};
        offline.down=offline.pressed=confirm;
        BagStep(&first,offline,1,owner);
        CHECK(share==after && !fake::debits);
    }
    std::puts("PASS held transfers stop at controller focus changes and disconnected pads cannot transfer stacks");

    reset();
    inventory(1,up); inventory(2,up);
    inventory(2,down);
    grid[1]={}; // The selected stone stack disappeared just before P2 confirmed.
    inventory(2,confirm);
    CHECK(share.empty() && BagOpen(2));
    inventory(1,left);
    CHECK(share.size()==1 && share.at(0)==1 && grid[2].amount==6);
    CloseBag(2);
    CHECK(BagOpen(1) && !BagOpen(2));
    std::puts("PASS a removed selection cannot transfer a different stack or move the partner cursor");

    reset();
    for (int i=0;i<11;++i) grid[i]={i,10+i};
    inventory(1,up); inventory(2,up);
    couch_input::Pad held{};
    held.connected=true;
    held.down=up;
    for (unsigned frame=2;frame<=8;++frame) {
        CHECK(BagStep(&first,held,frame,1));
        CHECK(BagStep(&first,held,frame,2));
    }
    inventory(1,XINPUT_GAMEPAD_RIGHT_SHOULDER);
    held.down=down;
    for (unsigned frame=1;frame<=21;++frame) {
        inventory(1,0);
        CHECK(BagStep(&first,held,frame,2));
    }
    inventory(1,give); inventory(2,confirm);
    CHECK(share.size()==2 && share.at(8)==18 && share.at(2)==12);
    inventory(1,XINPUT_GAMEPAD_LEFT_SHOULDER);
    inventory(1,give);
    CHECK(share.at(0)==10 && !fake::debits);
    CHECK(inventory(1,full) && !BagOpen(1) && BagOpen(2));
    CHECK(inventory(2,full) && !BagOpen(2));
    // The outer game controller, not BagStep, owns the vanilla menu handoff.
    CHECK(fake::callbacks==events);
    std::puts("PASS independent paging, held directions, repeat cadence and Y exit");

    reset();
    for (int i=0;i<10;++i) grid[i]={i,10+i};
    inventory(1,up);inventory(2,up);
    inventory(1,0);inventory(2,0);
    auto stick=[&](int owner,float x,float y) {
        couch_input::Pad raw{};raw.connected=true;raw.x=x;raw.y=y;
        CHECK(BagStep(&first,raw,1,owner));inventory(owner,0);
    };
    stick(1,.95f,.2f);stick(1,0,1); // 0 -> 1 -> 5
    stick(2,-1,0);stick(2,0,-1);stick(2,1,0);stick(2,0,1); // 9 -> 5 -> 6 -> clipped 9
    CHECK(share.empty());
    inventory(1,give);inventory(2,confirm);
    CHECK(share.size()==2 && share.count(5) && share.count(9) && share.at(5)==15 && share.at(9)==19);
    std::puts("PASS two-dimensional stick navigation, page traversal and incomplete last row");

    for (int winner : {1,2}) {
        reset();
        const int other=3-winner;
        preview(1); preview(2);
        craftPress(1,right);                 // two coal, costing four wood
        craftPress(2,down); craftPress(2,right); craftPress(2,right); // three bricks
        drawBoth();
        craftPress(winner,confirm);
        CHECK(fake::job==(winner==1?4:23) && fake::runs==(winner==1?2:3));
        CHECK(!craft::Active(winner));
        craftPress(other,confirm);
        CHECK(!craft::Active(other) && !BagOpen(1) && !BagOpen(2));
        CHECK(fake::job==(winner==1?4:23) && fake::runs==(winner==1?2:3));
        CHECK(grid[0].amount==(winner==1?8:12) && grid[1].amount==(winner==1?10:4));
        CHECK(grid[2].amount==(winner==1?6:3) && fake::debits==(winner==1?1:2));
        CHECK(!craft::Open(&first,&yyc::furnace,other));
        CHECK(fake::callbacks==events);
    }
    std::puts("PASS competing furnace confirmations, either owner wins without double charge");

    fake::job=-4; fake::runs=0;
    preview(1); preview(2);
    CHECK(craft::hostPanel.recipes[craft::hostPanel.row].item==4);
    CHECK(craft::panel.recipes[craft::panel.row].item==23 && craft::panel.quantity==1);
    std::puts("PASS each controller returns to its own last furnace recipe with a fresh quantity");
    reset();
    preview(1); preview(2);
    craftPress(1,cancel);
    CHECK(!BagOpen(1) && craft::Active(2));
    preview(1);
    fake::job=24; fake::runs=4;
    craftPress(1,confirm); craftPress(2,confirm);
    CHECK(!BagOpen(1) && !BagOpen(2) && fake::job==24 && fake::runs==4 && !fake::debits);
    for (int crafter : {1,2}) {
        reset();
        int partner=3-crafter;
        inventory(partner,up); inventory(partner,partner==1?give:confirm);
        CHECK(share.at(0)==12);
        preview(crafter); drawBoth();
        craftPress(crafter,confirm);
        CHECK(BagOpen(partner) && !BagOpen(crafter));
        inventory(partner,0);
        CHECK(share.at(0)==10 && grid[0].amount==10 && fake::job==4 && fake::debits==1);
    }
    CHECK(fake::callbacks==events);
    std::puts("PASS external furnace use invalidates both panels; crafting reconciles partner's open pack");

    for (int distant : {1,2}) {
        reset();
        int nearOwner=3-distant;
        preview(1); preview(2);
        auto& away=distant==1?first:second;
        away.x=130;
        CHECK(!craftPress(distant,full) && !craft::Active(distant));
        CHECK(craft::Active(nearOwner) && fake::job==-4 && !fake::debits);
        CHECK(craftPress(nearOwner,full));
        CHECK(!craft::Active(nearOwner) && !craftPress(nearOwner,full));
        away.x=0;
    }
    CHECK(fake::callbacks==events+2);
    std::puts("PASS owner-specific proximity and exactly one native menu request for Y");

    for (int failed : {1,2}) {
        reset();
        preview(1); preview(2);
        craftPress(failed,down);
        fake::failQueue=true;
        CHECK(!craftPress(failed,confirm));
        CHECK(!craft::Active(failed) && craft::Active(3-failed));
        CHECK(fake::job==-4 && !fake::runs && grid[1].amount==10 && grid[2].amount==6);
        fake::failQueue=false;
        CHECK(!craftPress(3-failed,confirm));
        CHECK(fake::job==4 && fake::runs==1 && grid[0].amount==10);
        CHECK(grid[1].amount==10 && grid[2].amount==6);
    }
    std::puts("PASS one owner's failed queue rolls back without invalidating the partner's preview");

    // Integration: production couch.cpp dispatches HostStep before Tick. Observe
    // Personal's host suppression and Tick's movement result separately. No fake
    // input queue is advanced until both consumers have seen the same frame.
    fake::host=&first;
    fake::dispatch=true;
    auto report=[](unsigned buttons) {
        couch_input::Pad p{};
        p.connected=true;
        p.pressed=p.down=buttons;
        return p;
    };
    namespace build=coop::couch_build;
    using build::Action;
    reset();
    CHECK(!build::Open(&first,0) && !build::Open(&first,3));
    CHECK(build::Open(&first,1) && build::Open(&first,2));
    CHECK(build::Selected(1)==1 && build::Selected(2)==1);
    auto axis=report(0);
    axis.y=.8f;
    CHECK(build::Step(&first,axis,1)==Action::None && build::Selected(1)==2);
    CHECK(build::Step(&first,axis,1)==Action::None && build::Selected(1)==2);
    CHECK(build::Step(&first,report(down|confirm),1)==Action::None && build::Selected(1)==3);
    build::Close(1);
    CHECK(build::Resume(&first,1,3) && build::Selected(1)==3);
    CHECK(build::Step(&first,report(confirm),1)==Action::None && build::Selected(1)==3);
    CHECK(build::Step(&first,report(down),1)==Action::None && build::Selected(1)==1);
    CHECK(build::Step(&first,report(XINPUT_GAMEPAD_LEFT_SHOULDER),2)==Action::None);
    CHECK(build::Selected(1)==1 && build::Selected(2)==5);
    CHECK(build::Step(&first,report(confirm),2)==Action::Place && build::Selected(2)==5);
    CHECK(build::Step(&first,report(full),2)==Action::Full && build::Active(2));
    CHECK(build::Step(&first,report(give),2)==Action::Land && build::Active(2));
    CHECK(build::Step(&first,report(cancel),2)==Action::None && !build::Active(2));
    CHECK(build::Selected(2)==-1 && build::Active(1));
    fake::stonePrice=11;
    CHECK(build::Step(&first,report(confirm),1)==Action::None && build::Active(1));
    fake::stonePrice=7;
    for (bool* blocked : {&fake::badRecipe,&fake::lockFurnace,&fake::noTable}) {
        *blocked=true;
        CHECK(build::Step(&first,report(confirm),1)==Action::None && build::Active(1));
        *blocked=false;
    }
    CHECK(build::Step(&first,report(confirm),1)==Action::None && build::Selected(1)==1);
    CHECK(build::Step(&first,report(confirm),1)==Action::Place && build::Selected(1)==1);
    CHECK(!fake::debits && !fake::cursorCount && grid[1].amount==10 && grid[0].amount==12);
    build::Close(1);
    std::puts("PASS two build pickers, categories, stick edges, stale unlocks, malformed costs and native price rechecks");
    auto frame=[&](unsigned p1,unsigned p2) {
        fake::primary=report(p1);
        HostStep(&first);
        return Tick(&first,&second,report(p2));
    };
    auto holdTravel=[&](int count) {
        auto held=report(confirm); held.pressed=0;
        for(int i=0;i<count;++i) {
            fake::primary=report(0);
            HostStep(&first);
            Tick(&first,&second,held);
            if(TravelProgress()) Confirmation(); // partner HUD drawn on each continued hold
        }
    };
    auto begin=[&]() {
        Reset();
        CHECK(!fake::hasPreview());
        reset();
        fake::menu=fake::placing=fake::fallen=false;
        fake::cursorCount=fake::verifiedStructure=0;
        CHECK(!fake::landOpen[0] && !fake::landOpen[1]);
        fake::hostRequests=fake::guestRequests=fake::buildTabs=0;
        CHECK(!fake::personal && !fake::hostBlocked && !fake::shared && !BorrowedMenu());
        CHECK(!frame(0,0)); // settle controller edges on first gameplay frame
        CHECK(fake::personal && !fake::hostBlocked);
    };
    begin();
    const int nativeBefore=fake::callbacks;
    CHECK(!frame(cancel,0)); // P1 B opens their own bag, P2 keeps moving.
    CHECK(fake::hostBlocked && BagOpen(1) && !BagOpen(2));
    CHECK(frame(0,full)); // P2 Y opens only their own bag.
    CHECK(fake::hostBlocked && BagOpen(1) && BagOpen(2) && !fake::shared);
    CHECK(frame(down,0));
    CHECK(frame(give,confirm));
    CHECK(share.at(1)==10 && share.at(0)==12 && fake::debits==0);
    CHECK(frame(cancel,0) && !fake::hostBlocked && !BagOpen(1) && BagOpen(2));
    CHECK(frame(0,cancel) && !BagOpen(2));
    CHECK(!frame(0,0) && !fake::menu && !fake::shared && !fake::hostRequests && !fake::guestRequests);
    CHECK(fake::callbacks==nativeBefore);
    std::puts("PASS HostStep and Tick keep unoccupied partner mobile; both packs work without native UI");
    for(int type:{112,125}) {
        fake::payoutType=type;
        fake::payoutLength=type==125?1:0;
        fake::payout=99;
        CHECK(!ReadyForCollection(&yyc::collection));
        ++fake::payoutLength;
        fake::payout=type==125?0:-4;
        CHECK(!ReadyForCollection(&yyc::collection));
        fake::payout=type==125?1:0;
        CHECK(ReadyForCollection(&yyc::collection));
    }
    std::puts("PASS empty, short and ready fish trap and bank arrays are checked without extending them");

    begin();
    CHECK(frame(up,up) && fake::hostBlocked && BagOpen(2));
    CHECK(frame(full,full)); // exactly one global request, P1 dispatches first
    CHECK(!BagOpen(1) && !BagOpen(2) && !fake::shared && !fake::hostBlocked);
    CHECK(fake::hostRequests==1 && !fake::guestRequests);
    CHECK(frame(up,right) && !BagOpen(1) && !fake::shared); // transition pending
    fake::menu=true;
    CHECK(frame(cancel,up) && !fake::personal && !BagOpen(2));
    CHECK(SideOpen(2) && frame(0,XINPUT_GAMEPAD_LEFT_THUMB) && !fake::shared && SideOpen(2));
    fake::menu=false;
    CHECK(frame(cancel,0) && !BagOpen(1) && !SideOpen(2)); // closing frame consumes side-pack input
    CHECK(fake::hostRequests==1 && !fake::guestRequests);
    std::puts("PASS simultaneous Y requests route only P1 and suppress panel reopening during native transition");

    begin();
    CHECK(frame(up,up));
    CHECK(frame(0,full) && fake::shared && BorrowedMenu());
    CHECK(!BagOpen(1) && !BagOpen(2) && !fake::personal);
    CHECK(!fake::hostRequests && fake::guestRequests==1);
    fake::menu=true;
    CHECK(frame(up,0) && fake::shared && !BagOpen(1));
    fake::menu=false; fake::placing=true;
    CHECK(frame(0,0) && fake::shared);
    fake::placing=false;
    CHECK(frame(0,0) && !fake::shared && !BorrowedMenu());
    CHECK(!frame(0,0) && fake::personal && !fake::hostBlocked);
    std::puts("PASS P2 handoff closes both packs, retains focus through placement and restores host control");

    begin();
    CHECK(frame(right,right) && !fake::shared && fake::hostBlocked);
    CHECK(build::Active(1) && build::Active(2) && BagOpen(1) && BagOpen(2));
    drawBoth();
    CHECK(frame(down,XINPUT_GAMEPAD_RIGHT_SHOULDER));
    CHECK(build::Selected(1)==2 && build::Selected(2)==5 && !fake::menu);
    CHECK(frame(cancel,0) && !BagOpen(1) && BagOpen(2) && !fake::hostBlocked);
    CHECK(frame(0,cancel) && !BagOpen(2));
    CHECK(!frame(right,0) && build::Active(1) && !BagOpen(2));
    CHECK(!frame(cancel,0) && !BagOpen(1));
    CHECK(!fake::debits && !fake::cursorCount);
    std::puts("PASS private build dispatch, independent browsing, closing and movement flags");
    begin();
    CHECK(frame(up,right) && !fake::shared && BagOpen(1));
    CHECK(frame(0,full) && fake::shared && !BagOpen(1));
    fake::menu=true;
    for (int i=0;i<24;++i) CHECK(frame(0,0));
    CHECK(fake::buildTabs==1);
    begin();
    CHECK(frame(0,right));
    CHECK(frame(0,full));
    fake::menu=true;
    CHECK(frame(0,down));
    for (int i=0;i<24;++i) CHECK(frame(0,0));
    CHECK(!fake::buildTabs);
    begin();
    CHECK(frame(0,right));
    CHECK(frame(0,full));
    for (int i=0;i<22;++i) frame(0,0);
    CHECK(!fake::shared && !BorrowedMenu() && !fake::buildTabs);
    std::puts("PASS Build opens one tab, cancels on manual navigation, and times out when the menu never appears");
    namespace land=coop::couch_land;
    begin();
    CHECK(frame(right,right) && frame(down,0) && frame(give,give));
    CHECK(land::Active(1) && land::Active(2) && !fake::shared && !fake::menu);
    CHECK(frame(cancel,0) && !land::Active(1) && land::Active(2));
    CHECK(build::Selected(1)==2 && build::Selected(2)==1);
    CHECK(frame(0,cancel) && !land::Active(2) && build::Active(2));
    CHECK(!fake::hostRequests && !fake::guestRequests && !fake::cursorCount);
    std::puts("PASS simultaneous land panels and B returns each owner to their own build selection");
    for (int owner : {1,2}) {
        for (unsigned choice : {confirm,full,0u}) {
            begin();
            fake::landAvailable=choice!=0;
            CHECK(frame(right,right));
            frame(owner==1?give:0,owner==2?give:0);
            CHECK(land::Active(owner)==bool(choice) && build::Active(owner) && build::Active(3-owner));
            if(choice==confirm) frame(owner==1?confirm:0,owner==2?confirm:0);
            CHECK(!fake::shared && !fake::hostRequests && !fake::guestRequests);
            frame(owner==1?full:0,owner==2?full:0);
            CHECK(!land::Active(owner) && !BagOpen(1) && !BagOpen(2) && fake::shared==(owner==2));
            CHECK(fake::hostRequests==(owner==1) && fake::guestRequests==(owner==2));
            fake::menu=true;
            for (int i=1;i<=65;++i) {
                frame(0,0);
                CHECK(fake::buildTabs==(i<19?0:i<38?1:2));
                CHECK(fake::focusCalls==(i<58?0:1));
            }
            CHECK(fake::observations>0 && !fake::cursorCount && !fake::debits);
            fake::landAvailable=true;
        }
        begin();
        frame(owner==1?right:0,owner==2?right:0);
        frame(owner==1?give:0,owner==2?give:0);
        frame(owner==1?full:0,owner==2?full:0);
        fake::menu=true;
        for (int i=0;i<42;++i) frame(0,0);
        CHECK(fake::buildTabs==2 && !fake::focusCalls);
        frame(owner==1?down:0,owner==2?down:0);
        for (int i=0;i<30;++i) frame(0,0);
        CHECK(!fake::focusCalls && !fake::debits);
        begin();
        frame(owner==1?right:0,owner==2?right:0);
        fake::stonePrice=11;
        frame(owner==1?confirm:0,owner==2?confirm:0);
        CHECK(build::Active(owner) && !fake::cursorCount && !fake::shared);
        fake::stonePrice=7;
        const auto hostX=first.x, guestX=second.x;
        first.x=39; second.x=58;
        frame(owner==1?confirm:0,owner==2?confirm:0);
        first.x=hostX; second.x=guestX;
        const auto* cursor=fake::byOwner(owner);
        CHECK(cursor && cursor->x==(owner==1?32:64) && cursor->y==0);
        CHECK(fake::cursorCount==1 && cursor->structure==1);
        CHECK(fake::verifiedStructure>0);
        CHECK(!build::Active(owner) && !fake::debits && !fake::shared && !fake::byOwner(3-owner));
        CHECK(frame(0,0)==(owner==2));
        CHECK(fake::hostBlocked==(owner==1) && !NativeUI(&first));
        frame(owner==1?cancel:0,owner==2?cancel:0);
        frame(0,0);
        CHECK(!fake::placing && !fake::hasPreview() && !fake::shared && !BorrowedMenu());
    }
    begin();
    frame(0,right);
    fake::rejectStructure=true;
    frame(0,confirm);
    fake::rejectStructure=false;
    CHECK(fake::verifiedStructure && !fake::placing && !fake::hasPreview() && build::Active(2));
    std::puts("PASS land fallback, Y, sign focus timing, manual focus cancellation and rejected structure cleanup");
    begin();
    CHECK(frame(right,right) && frame(down,0));
    fake::cursorUnavailable=true;
    frame(0,confirm);
    CHECK(build::Active(1) && build::Active(2) && !fake::shared && !fake::cursorCount);
    fake::cursorUnavailable=false;
    frame(confirm,confirm);
    namespace place=coop::couch_place;
    CHECK(fake::cursorCount==2 && !fake::shared && !fake::debits);
    CHECK(place::Active(1) && place::Active(2) && !build::Active(1) && !build::Active(2));
    CHECK(fake::byOwner(1)->structure==2 && fake::byOwner(2)->structure==1);
    CHECK(place::Focus(1) && place::Focus(2) && place::Focus(1)!=place::Focus(2));
    CHECK(!NativeUI(&first) && frame(0,0) && fake::hostBlocked);
    fake::placing=true;
    CHECK(NativeUI(&first));
    fake::placing=false;
    CHECK(!NativeUI(&first));
    std::puts("PASS a separate native placement cursor is detected even with two private cursors visible");
    frame(cancel,cancel);
    CHECK(!fake::hasPreview() && !BagOpen(1) && !BagOpen(2));
    std::puts("PASS competing build confirmations create distinct private previews without spending or shared handoff");
    for (int owner : {1,2}) {
        begin();
        auto turn=[&](unsigned actor,unsigned partner) {
            return owner==1?frame(actor,partner):frame(partner,actor);
        };
        turn(right,right);
        turn(0,confirm);
        auto* partner=place::Focus(3-owner);
        CHECK(partner && build::Active(owner));
        fake::rejectStructure=true;
        turn(confirm,0);
        fake::rejectStructure=false;
        CHECK(!place::Active(owner) && place::Focus(3-owner)==partner && build::Active(owner));
        turn(confirm,0);
        CHECK(place::Active(owner) && place::Focus(owner)!=partner && place::Focus(3-owner)==partner);
        turn(cancel,0);
        CHECK(!place::Active(owner) && place::Focus(3-owner)==partner);
        turn(right,0);
        turn(confirm,0);
        CHECK(place::Active(owner) && place::Focus(3-owner)==partner);
        fake::menu=true;
        turn(0,0);
        CHECK(!fake::hasPreview() && !BagOpen(1) && !BagOpen(2) && !fake::debits);
    }
    std::puts("PASS private preview survives partner failure, B and reopening, then native menu clears both");
    for (int owner : {1,2}) {
        begin();
        auto turn=[&](unsigned actor,unsigned partner) {
            return owner==1?frame(actor,partner):frame(partner,actor);
        };
        turn(right,up);
        turn(confirm,0);
        CHECK(place::Active(owner) && BagOpen(3-owner) && !fake::shared);
        turn(0,cancel);
        CHECK(place::Active(owner) && !BagOpen(3-owner));
        turn(0,up);
        CHECK(place::Active(owner) && BagOpen(3-owner));
        turn(0,full);
        CHECK(!fake::hasPreview() && !fake::placing && !BagOpen(1) && !BagOpen(2));
        CHECK(fake::hostRequests==(owner==2) && fake::guestRequests==(owner==1));
        CHECK(fake::shared==(owner==1));
        begin();
        turn(right,right);
        turn(confirm,confirm);
        CHECK(place::Active(owner) && place::Active(3-owner));
        CHECK(Tick(&first,&second,{}));
        CHECK(!fake::hasPreview() && !fake::placing && !fake::shared && !fake::debits);
    }
    std::puts("PASS placement coexists with the partner pack, closes for either full menu and clears on disconnect");

    begin();
    CHECK(HostStation(&yyc::furnace) && craft::Active(1) && !fake::debits);
    CHECK(!frame(confirm,0) && !fake::debits && !fake::menu);
    CHECK(!frame(confirm,0) && !fake::debits && craft::Active(1));
    CHECK(!frame(0,0) && !fake::debits);
    CHECK(!frame(cancel,0) && !craft::Active(1));
    CHECK(frame(0,up) && BagOpen(2));
    CHECK(HostStation(&yyc::furnace) && !HostStation(&yyc::furnace));
    CHECK(frame(0,0) && BagOpen(2) && craft::Active(1) && !fake::debits);
    CHECK(frame(cancel,0) && BagOpen(2) && !craft::Active(1));
    std::puts("PASS P1 native interaction opens personal station, preserves P2 pack, requires fresh confirmation");
    constexpr unsigned quick=couch_input::kLT | confirm;
    for(int owner:{1,2}) {
        begin();
        fake::stationX=owner==1?first.x:second.x;
        fake::stationY=42;fake::stationGap=26;
        if(owner==1) {
            fake::primary=report(confirm);
            CHECK(HostStation(&yyc::furnace));
        } else {
            for(int i=0;i<5;++i) frame(0,0);
            fake::glyphs=0;coop::couch_items::Draw(&second);CHECK(fake::glyphs==1);
            frame(0,confirm);
        }
        CHECK(craft::Active(owner) && !fake::menu && !fake::shared && !fake::debits);
        frame(0,0);CHECK(craft::Active(owner));
        fake::stationGap=26.1;
        frame(owner==1?confirm:0,owner==2?confirm:0);
        CHECK(!craft::Active(owner) && !fake::debits && !fake::menu);
        for(int variant:{0,1,2,3,4}) {
            begin();
            fake::stationX=owner==1?first.x:second.x;
            fake::stationY=variant==4?65:42;
            fake::stationGap=variant==1?27:24;
            fake::rangeMissing=variant==2;
            fake::blocker=variant==3?123:-4;
            frame(owner==1?quick:0,owner==2?quick:0);
            CHECK(craft::Active(owner)==(variant==0) && !fake::menu && !fake::debits);
            fake::rangeMissing=false;fake::blocker=-4;
        }
    }
    fake::stationY=0;fake::stationGap=27;
    std::puts("PASS both owners open private furnace from above at 42px, LT+A and payment recheck native gap and walls");
    begin();fake::blocker=123;
    CHECK(frame(quick,quick) && !craft::Active(1) && !craft::Active(2) && !fake::menu && !fake::debits);
    begin();fake::blocker=100;
    CHECK(frame(quick,quick) && craft::Active(1) && craft::Active(2) && !fake::debits);
    fake::blocker=-4;
    std::puts("PASS quick crafting for both players blocks through a wall but accepts the station's own collision");
    begin();
    CHECK(frame(quick,quick));
    CHECK(craft::Active(1) && craft::Active(2) && fake::hostBlocked && !fake::menu);
    CHECK(frame(right,down));
    CHECK(frame(confirm,confirm));
    CHECK(!BagOpen(1) && !BagOpen(2) && fake::job==4 && fake::runs==2);
    CHECK(fake::debits==1 && grid[0].amount==8 && grid[1].amount==10 && grid[2].amount==6);
    CHECK(!frame(0,0) && !fake::hostBlocked && !fake::shared);
    begin();
    CHECK(frame(quick,quick) && frame(full,confirm));
    CHECK(fake::menu && !fake::shared && fake::callbacks==nativeBefore+1);
    CHECK(!BagOpen(1) && !BagOpen(2) && !fake::debits && fake::job==-4);
    begin();
    CHECK(frame(quick,quick) && frame(0,full));
    CHECK(fake::menu && fake::shared && fake::callbacks==nativeBefore+2);
    CHECK(!BagOpen(1) && !BagOpen(2) && !fake::debits && fake::job==-4);
    std::puts("PASS production dispatch resolves same-station confirms once and full furnace requests for either owner");

    begin();
    CHECK(frame(up,up));
    fake::primary={};
    HostStep(&first);
    CHECK(!fake::personal && !BagOpen(1) && BagOpen(2));
    CHECK(Tick(&first,&second,{})); // P2 disconnect
    CHECK(!BagOpen(1) && !BagOpen(2) && !fake::shared && !fake::hostBlocked);
    begin();
    CHECK(frame(quick,quick));
    Reset();
    CHECK(!BagOpen(1) && !BagOpen(2) && !fake::personal && !fake::shared);
    begin();
    CHECK(frame(0,up) && BagOpen(2));
    fake::menu=true;
    CHECK(frame(0,XINPUT_GAMEPAD_LEFT_THUMB) && !fake::shared && !BagOpen(2));
    fake::menu=false;
    begin();
    CHECK(frame(up,XINPUT_GAMEPAD_LEFT_THUMB));
    CHECK(fake::shared && !fake::personal && !BagOpen(1) && !BorrowedMenu());
    CHECK(Tick(&first,&second,{}));
    CHECK(!fake::shared && !fake::hostBlocked);
    begin();
    CHECK(frame(0,right) && !fake::shared && frame(0,full) && fake::shared);
    Reset();
    CHECK(!fake::shared && !BorrowedMenu());
    fake::menu=true;
    for (int i=0;i<23;++i) CHECK(frame(0,0));
    CHECK(!fake::buildTabs && !fake::personal);
    std::puts("PASS host disconnect, guest unplug, room reset, manual handoff and pending build cleanup");
    for(int owner : {1,2}) {
        auto turn=[&](unsigned actor,unsigned partner) {return owner==1?frame(actor,partner):frame(partner,actor);};
        auto pause=[&]() {
            turn(full,0);
            fake::menu=true;
            for(int i=0;i<20;++i) turn(0,0);
            CHECK(!BagOpen(1) && !BagOpen(2));
            fake::menu=false;
            for(int i=0;i<6;++i) turn(0,0);
            CHECK(!BagOpen(owner) && !fake::shared && !fake::debits);
        };
        begin();
        turn(up,up);turn(0,down);pause();
        CHECK(BagOpen(3-owner) && BookmarkBag(3-owner).item==1);
        begin();
        fake::tree[0]=fake::tree[16]=1;
        turn(up,left);turn(0,0);turn(0,right);pause();
        CHECK(BookmarkBag(3-owner).quickSkills && BookmarkBag(3-owner).skill==16);
        turn(0,cancel);CHECK(!BagOpen(3-owner));
        fake::tree[0]=fake::tree[16]=0;
        begin();
        turn(up,up);turn(0,XINPUT_GAMEPAD_LEFT_THUMB);turn(0,right);pause();
        CHECK(BookmarkBag(3-owner).requests);
        begin();
        grid[3]={54,5};grid[4]={84,10};
        turn(up,up);turn(0,toolsButton);turn(0,down);
        const int chosen=BookmarkBag(3-owner).tool;
        CHECK(chosen==121);
        turn(0,left);turn(0,down);
        CHECK(BookmarkBag(3-owner).supply==84);
        pause();
        CHECK(BookmarkBag(3-owner).supply==84);
        turn(0,cancel);turn(0,0);
        CHECK(BookmarkBag(3-owner).tool==chosen && !BookmarkBag(3-owner).supplies);
        begin();
        turn(up,right);turn(0,down);turn(0,confirm);
        CHECK(place::Active(3-owner) && fake::cursorCount==1);
        pause();
        CHECK(!fake::hasPreview() && build::Selected(3-owner)==2);
        CHECK(fake::cursorCount==1 && fake::debits==0);
        begin();
        turn(up,right);turn(0,down);turn(0,give);pause();
        CHECK(land::Active(3-owner) && build::Selected(3-owner)==2);
        begin();
        turn(up,quick);pause();
        CHECK(craft::Active(3-owner));
        begin();
        turn(up,quick);turn(full,0);fake::menu=true;
        turn(0,0);fake::stationX=149;fake::menu=false;
        for(int i=0;i<6;++i) turn(0,0);
        CHECK(!BagOpen(3-owner) && !fake::debits);
        fake::stationX=0;
        begin();
        turn(up,up);turn(full,0);fake::menu=true;
        turn(0,cancel);fake::menu=false;
        for(int i=0;i<6;++i) turn(0,0);
        CHECK(!BagOpen(3-owner));
    }
    std::puts("PASS restored stack, request, build, map and station with fresh data after either shared menu");
    std::puts("PASS nested supply and tool selections resume, interrupted placements return to a blueprint without spending");
    std::puts("PASS distant station, cancellation and reset discard pending private panels");
    begin();
    fake::stationX=130;
    yyc::npc.x=second.x+18;
    fake::requestCount=1;
    fake::requested=3;
    frame(0,confirm);
    CHECK(fake::conversations==0 && !fake::menu);
    frame(0,confirm);
    CHECK(fake::conversations==0 && Confirmation().find("request 3")!=std::string::npos);
    fake::requested=7;
    frame(0,confirm);
    CHECK(fake::conversations==0 && !fake::menu && Confirmation().find("request 7")!=std::string::npos);
    ++fake::epoch;
    frame(0,confirm);
    CHECK(fake::conversations==0 && !Confirmation().empty());
    fake::reqLength=4;
    frame(0,confirm);frame(0,confirm);
    CHECK(fake::conversations==0 && Confirmation().empty());
    fake::reqLength=2;
    frame(0,confirm);
    CHECK(!Confirmation().empty());
    frame(0,confirm);
    CHECK(fake::conversations==1 && fake::menu && fake::shared && !fake::debits);
    frame(0,confirm);
    CHECK(fake::conversations==1);
    std::puts("PASS P2 talk, changed item requirement re-confirmation and one native dialogue handoff");
    std::puts("PASS no invisible, unfocused or unsupported NPC request confirmation");
    begin();fake::stationX=130;fake::reqLength=0;fake::delayed=true;
    grid[3]={54,2};share[54]=1;
    fake::hostEnergy=20;coop::home::Data().energy=10;
    frame(0,confirm);CHECK(Confirmation()=="a again to talk");
    frame(0,down);CHECK(!fake::debits && Confirmation().empty());
    frame(0,confirm);CHECK(Confirmation()=="a again to talk");frame(0,confirm);
    CHECK(!fake::menu && !fake::shared && fake::conversations==2);
    frame(down,down);frame(left,left);
    CHECK(!fake::debits && !BagOpen(1) && !BagOpen(2));
    fake::menu=true;frame(0,0);CHECK(fake::shared);
    fake::requestCount=0;fake::delayed=false;fake::reqLength=2;
    std::puts("PASS delayed native dialogue is assigned to P2 with no automatic input");
    for(int object : {150,151,152}) {
        begin();fake::stationX=128;
        yyc::chest.x=second.x+17;
        fake::chestKind=object;
        fake::usable=true;
        int opened=fake::opened;
        fake::grounded=false;
        frame(0,confirm); frame(0,confirm);
        fake::grounded=true;fake::blocker=123;
        frame(0,confirm); frame(0,confirm);
        fake::blocker=-4; fake::unloaded=true;
        frame(0,confirm); frame(0,confirm);
        fake::unloaded=false;
        frame(0,confirm);
        CHECK(fake::opened==opened && !fake::menu);
        CHECK(Confirmation()==(object==150?"a again   use 1 key":"a again to open chest"));
        frame(0,confirm);
        CHECK(fake::opened==opened+1 && fake::menu && !fake::debits);
        fake::menu=false;
        for(int i=0;i<20;++i) frame(0,0);
        frame(0,confirm);frame(0,confirm);
        CHECK(fake::opened==opened+1);
        fake::chestKind=0;
    }
    std::puts("PASS three treasure events, blocked, unloaded, airborne and already opened chest guards");
    for(int kind:{71,72,73}) {
        begin();fake::stationX=128;fake::usable=true;fake::piece=kind;
        yyc::puzzle.x=second.x+9;
        const auto count=fake::animalCalls;
        CHECK(CurrentAnimal(&second,&yyc::puzzle,kind));
        yyc::puzzle.x+=2;CHECK(CurrentAnimal(&second,&yyc::puzzle,kind));
        yyc::puzzle.x+=40;CHECK(!CurrentAnimal(&second,&yyc::puzzle,kind));
        frame(0,confirm);yyc::puzzle.x=second.x+9;
        fake::blocker=333;frame(0,confirm);fake::blocker=-4;
        fake::animalGap=16.1;frame(0,confirm);fake::animalGap=16;
        fake::rangeMissing=true;frame(0,confirm);fake::rangeMissing=false;
        fake::animalAlpha=0;frame(0,confirm);fake::animalAlpha=1;
        fake::animalDroid=true;frame(0,confirm);fake::animalDroid=false;
        fake::missingDelay=true;frame(0,confirm);fake::missingDelay=false;
        fake::usable=false;frame(0,confirm);fake::usable=true;
        fake::animalDelay=1;frame(confirm,confirm);fake::animalDelay=0;
        CHECK(fake::animalCalls==count && !fake::acting && !fake::menu);
        frame(0,confirm);
        CHECK(fake::animalCalls==count+1 && !fake::acting && fake::animalDelay==1800);
        for(int i=0;i<16;++i)frame(0,0);
        frame(0,confirm);
        CHECK(fake::animalCalls==count+1 && !fake::debits && !fake::shared && !fake::menu);
        fake::piece=fake::animalDelay=0;
    }
    std::puts("PASS moving chicken, sheep and deer use P2 context once, with cooldown, droid, range and wall checks");
    begin();fake::stationX=149;fake::usable=true;fake::piece=65;yyc::puzzle.x=second.x+9;
    fake::guestHP=3;fake::guestHPMax=5;fake::guestEnergy=72;fake::guestEnergyMax=100;
    {
        auto& fairyGuest=coop::home::Data();
        const auto initial=fairyGuest;
        fairyGuest.hp=1;fairyGuest.hpMax=3;fairyGuest.energy=12;fairyGuest.energyMax=24;
        const double hostHP=fake::hostHp,hostEnergy=fake::hostEnergy;
        const int before=fake::fairyHeals;
        fake::blocker=333;
        frame(0,confirm);CHECK(fake::fairyHeals==before);
        fake::blocker=-4;fake::animalGap=16.1;
        frame(0,confirm);CHECK(fake::fairyHeals==before);
        fake::animalGap=12;fake::usable=false;
        frame(0,confirm);CHECK(fake::fairyHeals==before);
        fake::usable=true;for(int i=0;i<6;++i) frame(0,0);
        fake::glyphs=0;coop::couch_items::Draw(&second);CHECK(fake::glyphs==1);
        frame(0,confirm);frame(0,confirm);
        CHECK(fake::fairyHeals==before+1 && fairyGuest.hp==3 && fairyGuest.energy==24);
        CHECK(fake::hostHp==hostHP && fake::hostEnergy==hostEnergy && !fake::shared && !fake::acting);
        CHECK(fake::guestHP==3 && fake::guestHPMax==5 && fake::guestEnergy==72 && fake::guestEnergyMax==100);
        fairyGuest=initial;
    }
    std::puts("PASS a field fairy restores both guest vitals through the native heal without changing the host's");
    for(int kind:{65,66,67,68,69}) {
        begin();fake::stationX=149;fake::usable=true;fake::piece=kind;yyc::puzzle.x=second.x+9;
        const unsigned collect=kind==65?confirm|couch_input::kLT:confirm;
        const auto before=fake::captures;
        const auto vitals=coop::home::Data();
        fake::grid[0]={112,0};fake::grid[1]={-4,0};frame(0,0);
        if(kind!=65) {
            fake::glyphs=0;coop::couch_items::Draw(&second);CHECK(!fake::glyphs);
            frame(0,collect);CHECK(fake::captures==before && fake::piece==kind);
        }
        for(int i=0;i<16;++i) frame(0,0);
        fake::grid[0].amount=1;
        frame(0,collect);frame(0,collect);
        CHECK(fake::captures==before+1 && fake::grid[0].amount==0 && fake::grid[1].amount==1);
        CHECK(coop::home::Data().hp==vitals.hp && coop::home::Data().energy==vitals.energy && !fake::shared);
        fake::piece=0;
    }
    std::puts("PASS a guest bottles a fairy or any insect with one native event and one shared empty bottle");
    begin();fake::usable=true;fake::piece=66;yyc::puzzle.x=second.x+9;
    fake::grid[0]={112,0};fake::grid[1]={-4,0};fake::stationX=second.x+11;
    fake::stationGap=10;fake::callbacks=0;
    frame(0,0);
    frame(0,confirm);
    CHECK(fake::piece==66 && fake::callbacks==0 && coop::couch_craft::Active(2));
    fake::piece=0;fake::stationGap=27;
    Reset();
    std::puts("PASS insects with no empty bottle leave nearby station controls available");
    fake::grid[0]={-4,0};fake::grid[1]={-4,0};

    begin();fake::stationX=128;fake::piece=70;fake::usable=true;
    yyc::puzzle.x=second.x+8;
    const int petBefore=fake::animalCalls;
    frame(0,confirm);fake::piece=79;
    BeginInteractionFrame();CHECK(ClaimPet(778));
    frame(confirm,confirm);CHECK(fake::animalCalls==petBefore);
    BeginInteractionFrame();
    frame(0,0);frame(0,confirm);
    CHECK(fake::animalCalls==petBefore+1 && !fake::acting && !fake::debits && !fake::shared);
    fake::piece=0;
    std::puts("PASS shared pet uses one fresh A and skips a simultaneous P1 pet event, cows have no free action");
    begin();fake::stationX=128;fake::chestKind=150;fake::usable=true;
    frame(0,confirm);CHECK(!Confirmation().empty());
    auto chord=report(confirm);chord.down|=give;
    HostStep(&first);CHECK(Tick(&first,&second,chord));
    CHECK(Confirmation().empty() && !fake::menu && !fake::shared && fake::usable);
    fake::chestKind=0;
    std::puts("PASS a new chest press during a held attack cancels the offer instead of spending a key");
    begin();fake::stationX=second.x+24;fake::crowded=true;fake::blocker=222;
    frame(0,confirm);CHECK(!craft::Active(2) && !fake::menu);
    fake::blocker=-4;frame(0,confirm);
    CHECK(craft::Active(2) && !fake::shared && !fake::debits);
    fake::crowded=false;
    std::puts("PASS ordinary P2 interaction finds an adjacent station among clutter and still respects walls");
    begin();
    share[0]=6;
    frame(up,confirm);
    CHECK(BagOpen(1) && craft::Active(2) && !fake::shared && !fake::menu);
    frame(0,right);frame(0,confirm);
    CHECK(grid[0].amount==8 && share.at(0)==2 && fake::job==4 && fake::runs==2 && BagOpen(1));
    std::puts("PASS ordinary P2 station action stays private and uses its own backpack allocation first");
    begin();
    share[0]=6;
    frame(0,quick);fake::failQueue=true;
    frame(0,confirm);
    CHECK(grid[0].amount==12 && share.at(0)==6 && fake::job==-4);
    std::map<int,int> before;
    CHECK(Backpack(&first,before));
    ReconcileSpend(&first,before);
    CHECK(share.at(0)==6);
    grid[0].amount=2;
    ReconcileSpend(&first,before);
    CHECK(!share.count(0) && grid[0].amount==2);
    std::puts("PASS no share charge on rollback or unchanged stock and no negative allocation on overspend");
    for(int room : {8,14}) for(int type : {164,180,181,182,190,191,193,200,205,207}) {
        begin();
        fake::area=room;fake::stationX=149;fake::piece=type;fake::usable=true;
        yyc::puzzle.x=second.x+16;
        const int beforeUses=fake::uses;
        if(room!=8) {
            fake::barrier=120;frame(0,confirm);CHECK(fake::uses==beforeUses);
            fake::barrier=-4;
        }
        if(type==180 || type==181 || type==182 || type==190 || type==205) {
            fake::usable=false;frame(0,confirm);CHECK(fake::uses==beforeUses);
            fake::usable=true;
        }
        frame(0,confirm);frame(0,confirm);
        CHECK(fake::uses==beforeUses+1 && !fake::acting && !fake::shared && !fake::debits);
        fake::piece=0;
    }
    std::puts("PASS ten puzzle controls across two room types, including contact, barrier and solved guards");
    begin();fake::area=17;fake::chestKind=150;
    frame(0,confirm);CHECK(!Confirmation().empty());frame(0,confirm);
    CHECK(fake::opened==4 && fake::menu && fake::shared);
    std::puts("PASS supported dungeon treasure event uses the native inventory owner");
    fake::chestKind=0;
    for(int room:{22,23,24}) {
        begin();
        fake::area=room;fake::piece=room==22?186:room==23?166:172;
        yyc::puzzle.x=second.x+16;
        fake::usable=true;fake::bundle=3;
        const int beforeUses=fake::uses;
        frame(0,confirm);frame(0,confirm); // a prompt must actually have been drawn
        CHECK(!fake::menu && fake::uses==beforeUses);
        CHECK(Confirmation()==(room==22?"a again   read bookcase":room==23?"a again   p1 wardrobe":"a again   open bundle 4"));
        frame(0,confirm|give);CHECK(!fake::menu && Confirmation().empty());
        frame(0,confirm);CHECK(!Confirmation().empty());
        ++yyc::puzzle.x;
        frame(0,confirm);CHECK(!Confirmation().empty() && fake::uses==beforeUses);
        if(room==24) {
            fake::bundle=4;frame(0,confirm);
            CHECK(!fake::menu && Confirmation()=="a again   open bundle 5");
        }
        frame(0,confirm);frame(0,confirm);
        CHECK(fake::menu && fake::shared && !fake::debits && fake::uses==beforeUses+1);
        fake::piece=0;
    }
    std::puts("PASS P2 bookcase, wardrobe and museum menu require a visible matching confirmation and one native handoff");
    begin();fake::area=24;fake::piece=172;
    yyc::puzzle.x=second.x+12;
    const int beforeInterior=fake::uses;
    for(int i=0;i<8;++i) {
        fake::bundle=i==0?-1:i==1?8:0;
        fake::door=i==2?999:-4;
        fake::blocker=i==3?123:-4;
        fake::barrier=i==4?124:-4;
        fake::usable=i!=5;
        fake::piece=i==6?173:i==7?166:172;
        frame(0,confirm);CHECK(Confirmation().empty() && !fake::menu && fake::uses==beforeInterior);
    }
    fake::piece=0;
    std::puts("PASS museum rejects invalid bundles, walls, exits, disabled targets, displays and wrong-room furniture");
    begin();fake::area=24;fake::piece=172;fake::blocker=8888;
    yyc::puzzle.x=second.x+40;fake::baseRadius=64;
    frame(0,confirm);CHECK(Confirmation().empty());
    fake::baseRadius=32;fake::displayEdge=999;
    frame(0,confirm);CHECK(Confirmation().empty());
    fake::displayEdge=-4;yyc::puzzle.x=second.x+46;
    frame(0,confirm);CHECK(Confirmation().empty());
    yyc::puzzle.x=second.x+40;
    frame(0,confirm);CHECK(Confirmation()=="a again   open bundle 1");
    frame(0,confirm);CHECK(fake::menu && fake::shared && !fake::debits);
    fake::piece=0;fake::blocker=-4;
    std::puts("PASS nearby museum stand allows its own solid base only with clear access to the edge of the display");
    begin();fake::area=24;fake::piece=172;fake::blocker=8888;
    const double originalX=second.x;
    second.x=160.8;fake::guestY=275.4;
    yyc::puzzle.x=160;fake::displayY=240;fake::wave=-8;
    frame(0,confirm);CHECK(Confirmation().empty());
    fake::wave=-.1;frame(0,confirm);CHECK(Confirmation()=="a again   open bundle 1");
    for(int i=0;i<36;++i) {
        fake::wave=-double(i%9)*.5;
        frame(0,0);
        CHECK(!fake::menu && Confirmation()=="a again   open bundle 1");
    }
    fake::wave=-3.97;frame(0,confirm);
    CHECK(fake::shared && fake::menu && !fake::debits);
    second.x=originalX;fake::guestY=fake::displayY=fake::wave=0;
    fake::piece=0;fake::blocker=-4;
    std::puts("PASS museum confirmation survives a moving bundle above the fixed farming pedestal while rejecting out-of-range motion");
    begin();fake::area=24;fake::requestCount=1;
    yyc::npc.x=second.x+12;
    const int beforeTalk=fake::conversations;
    fake::npcKind=48;frame(0,confirm);CHECK(Confirmation().empty());
    fake::npcKind=53;fake::reqLength=3;frame(0,confirm);CHECK(Confirmation().empty());
    fake::reqLength=2;fake::requested=3;frame(0,confirm);CHECK(Confirmation().find("request 3")!=std::string::npos);
    fake::requested=5;frame(0,confirm);
    CHECK(fake::conversations==beforeTalk && Confirmation().find("request 5")!=std::string::npos);
    frame(0,confirm);
    CHECK(fake::conversations==beforeTalk+1 && fake::shared && fake::menu && !fake::debits);
    fake::npcKind=48;fake::requestCount=0;
    std::puts("PASS museum archaeologist request confirms current cost, refuses unknown rows and delegates to the game");
    for(int room:{22,24}) {
        begin();fake::area=room;fake::usable=true;fake::grounded=true;
        yyc::chest.x=second.x+10;
        const int prior=fake::opened;
        fake::chestKind=room==22?150:151;
        frame(0,confirm);CHECK(Confirmation().empty());
        fake::chestKind=room==22?151:150;
        if(room==24) {
            fake::bundle=-4;frame(0,confirm);CHECK(Confirmation().empty());
            fake::bundle=7;
        }
        frame(0,confirm);CHECK(fake::opened==prior && !Confirmation().empty());
        frame(0,confirm);CHECK(fake::opened==prior+1 && fake::shared && !fake::debits);
        fake::chestKind=0;
    }
    std::puts("PASS only a tower small chest or an identified museum reward is offered, always through native confirmation");
    for(int hz:{30,38,60,120}) {
        coop::ConfirmHold meter{};
        int n=meter.Sample(0,0);
        for(int i=1;i<hz;++i) {
            n=meter.Sample(n,60000*i/hz);
            CHECK(n>0 && n<60);
        }
        CHECK(meter.Sample(n,60000)==60);
        CHECK(meter.Sample(59,610000)==0);
    }
    std::puts("PASS one-second shared holds at 30, 38, 60 and 120 Hz, with no free progress through a stall");
    for(int hz:{30,38,60,120}) {
        coop::ConfirmHold meter{};
        int n=meter.Sample(0,0,75);
        for(int i=1;60000*i/hz<75000;++i) {
            n=meter.Sample(n,60000*i/hz,75);
            CHECK(n>0 && n<75);
        }
        CHECK(meter.Sample(n,75000,75)==75);
        CHECK(meter.Sample(74,90001,75)==0);
    }
    std::puts("PASS boss sigils require a continuous 1.25 seconds at four frame rates");
    {
        coop::PackTap tap;
        auto start=[&](){
            CHECK(!tap.Sample(true,true,false,1,7,0));
            CHECK(!tap.Sample(false,true,false,1,7,9000));
        };
        start();CHECK(tap.Sample(false,false,true,1,7,16200));
        CHECK(!tap.Sample(false,false,true,1,7,16201));
        start();CHECK(!tap.Sample(false,false,true,1,7,18000));
        start();CHECK(!tap.Sample(false,false,true,2,7,16200));
        start();CHECK(!tap.Sample(false,false,true,1,8,16200));
        CHECK(!tap.Sample(true,true,false,1,7,0));
        CHECK(!tap.Sample(false,false,true,1,7,15001));
    }
    std::puts("PASS pack tap requires a short press, same slot, continuous focus and fresh release");
    for(int owner:{1,2}) {
        begin();fake::area=8;fake::stationX=149;fake::piece=165;
        fake::guestY=28;yyc::puzzle.x=owner==1?first.x:second.x;
        const int beforeTrip=fake::trips;
        fake::usable=true;
        auto start=[&]() {
            frame(owner==1?confirm:0,owner==2?confirm:0);
            if(owner==1) CHECK(HostStation(&yyc::puzzle));
            CHECK(Confirmation().find(owner==1?"p1  hold a":"p2  hold a")!=std::string::npos);
        };
        auto hold=[&](int count) {
            auto h=report(confirm);h.pressed=0;
            while(count-->0) {
                fake::primary=owner==1?h:report(0);
                HostStep(&first);
                Tick(&first,&second,owner==2?h:report(0));
                if(TravelProgress()) Confirmation();
            }
        };
        if(owner==1) {
            fake::primary=report(confirm);fake::primary.pressed=0;
            CHECK(HostStation(&yyc::puzzle) && !TravelProgress());
            frame(0,0);
        }
        start();hold(29);frame(0,0);CHECK(!TravelProgress() && fake::trips==beforeTrip);
        start();hold(35);fake::blocker=333;hold(1);CHECK(!TravelProgress() && fake::trips==beforeTrip);
        fake::blocker=-4;frame(0,0);
        start();hold(29);++yyc::puzzle.x;hold(1);CHECK(!TravelProgress() && fake::trips==beforeTrip);
        --yyc::puzzle.x;frame(0,0);
        start();hold(58);CHECK(fake::trips==beforeTrip);
        hold(1);CHECK(fake::trips==beforeTrip+1 && !TravelProgress() && !fake::shared && !fake::debits);
        fake::changing=0;fake::piece=0;
    }
    std::puts("PASS both initiators must hold on the same visible travel target without releasing");
    for(int object:{165,171,185,192,197,198,203}) {
        begin();fake::area=8;fake::stationX=149;fake::piece=object;
        fake::guestY=28;yyc::puzzle.x=second.x;
        const int beforeTrip=fake::trips;
        fake::usable=false;frame(0,confirm);CHECK(Confirmation().empty());
        fake::usable=true;fake::guestY=-9;frame(0,confirm);CHECK(Confirmation().empty());
        fake::guestY=28;fake::blocker=333;frame(0,confirm);CHECK(Confirmation().empty());
        fake::blocker=-4;frame(0,confirm);frame(0,confirm);
        CHECK(fake::trips==beforeTrip && Confirmation().find("hold a")!=std::string::npos);
        holdTravel(58);CHECK(fake::trips==beforeTrip);holdTravel(1);
        CHECK(fake::trips==beforeTrip+1 && !fake::shared && !fake::debits && Confirmation().empty());
        fake::changing=0;fake::piece=0;
    }
    std::puts("PASS P2 leads at seven enabled entrances from the front with a displayed offer and one native travel event");
    for(int room:{14,15,16,17,22,23,24}) {
        begin();fake::area=room;fake::piece=276;fake::usable=false;
        yyc::puzzle.x=second.x;fake::guestY=-30;
        const int beforeTrip=fake::trips;
        frame(0,confirm);CHECK(Confirmation().empty());
        fake::guestY=-16;
        fake::barrier=123;frame(0,confirm);CHECK(Confirmation().empty());
        fake::barrier=-4;frame(0,confirm);CHECK(Confirmation().find("hold a")!=std::string::npos);
        fake::changing=324;frame(0,confirm);CHECK(Confirmation().empty());
        fake::changing=0;frame(0,confirm);CHECK(Confirmation().find("hold a")!=std::string::npos);
        frame(confirm,confirm);CHECK(Confirmation().empty());
        frame(up,confirm);CHECK(BagOpen(1) && Confirmation().empty());
        frame(cancel,0);frame(0,confirm);CHECK(!Confirmation().empty());
        fake::changing=287;frame(0,confirm);CHECK(Confirmation().empty() && fake::trips==beforeTrip);
        fake::changing=0;frame(0,confirm);CHECK(!Confirmation().empty());
        holdTravel(59);CHECK(fake::trips==beforeTrip+1 && !fake::shared && !fake::debits);
        fake::changing=0;fake::piece=0;
    }
    std::puts("PASS P2 leads back from four dungeons and three interiors while respecting range, barriers, P1 actions and fades");
    begin();fake::stationX=140;fake::usable=true;
    for(int room:{8,18,19,20,21}) {
        fake::area=room;fake::piece=276;frame(0,confirm);CHECK(Confirmation().empty());
    }
    fake::area=16;fake::piece=198;frame(0,confirm);CHECK(Confirmation().empty());
    fake::area=8;fake::piece=209;frame(0,confirm);CHECK(Confirmation().empty());
    std::puts("PASS no wrong-room entrances, ordinary door offers in space towers or other dungeon gates");
    fake::piece=0;fake::guestY=0;
    for(int room:{14,16,17}) {
        begin();fake::area=room;fake::piece=75;fake::usable=true;
        yyc::puzzle.x=second.x+16;
        fake::keyOwner=-4;
        const int beforeKeys=fake::keyUses;
        frame(0,confirm);frame(0,confirm);
        CHECK(fake::keyUses==beforeKeys && Confirmation()=="a again   key follows p1");
        frame(0,confirm);
        CHECK(fake::keyUses==beforeKeys+1 && fake::keyOwner==42 && !fake::debits &&
              !fake::acting && !fake::shared && !fake::menu && Confirmation().empty());
        for(int i=0;i<20;++i) frame(0,0);
        frame(0,confirm);frame(0,confirm);
        CHECK(fake::keyUses==beforeKeys+1 && Confirmation().empty());
        fake::piece=0;
    }
    std::puts("PASS P2 requests the native boss key once for the saved player without a puppet, inventory debit or gate event");
    begin();fake::area=16;fake::piece=75;fake::keyOwner=-4;fake::usable=false;
    fake::keyFreeze=180;
    frame(0,confirm);frame(0,confirm);
    CHECK(fake::keyUses==3 && Prompt()=="boss key   thaw with fire" && Confirmation().empty());
    fake::keyFreeze=0;
    frame(0,confirm);CHECK(Confirmation().empty());
    fake::usable=true;
    frame(0,confirm);CHECK(!Confirmation().empty());
    fake::keyFreeze=1;
    frame(0,confirm);CHECK(Confirmation().empty() && fake::keyUses==3);
    fake::keyFreeze=0;
    for(int invalid:{0x435,0x443}) {
        fake::missingKeyField=invalid;
        frame(0,confirm);CHECK(Confirmation().empty());
    }
    fake::missingKeyField=0;
    std::puts("PASS frozen, refrozen, inactive and incomplete boss keys never grant a native pickup");
    for(int blocked=0;blocked<8;++blocked) {
        fake::area=14;fake::piece=75;fake::keyOwner=-4;fake::stationX=149;
        fake::changing=0;fake::barrier=fake::blocker=-4;yyc::puzzle.x=second.x+16;
        frame(0,confirm);CHECK(!Confirmation().empty());
        if(blocked==0) fake::area=8;
        if(blocked==1) fake::keyOwner=42;
        if(blocked==2) fake::keyOwner=999;
        if(blocked==3) fake::changing=287;
        if(blocked==4) fake::barrier=123;
        if(blocked==5) fake::blocker=321;
        if(blocked==6) yyc::puzzle.x=second.x+40;
        frame(blocked==7?confirm:0,confirm);
        CHECK(Confirmation().empty() && fake::keyUses==3 && !fake::debits);
    }
    std::puts("PASS boss key confirmation rechecks room, ownership, transition, barrier, range and competing P1 input");
    fake::piece=0;
    begin();fake::area=16;fake::chestKind=153;yyc::chest.x=second.x+16;
    const int beforeIceChest=fake::opened;
    fake::usable=false;fake::grounded=true;fake::keyFreeze=180;
    frame(0,confirm);frame(0,confirm);
    CHECK(Confirmation().empty() && Prompt()=="chest   thaw with fire" && fake::opened==beforeIceChest);
    fake::keyFreeze=0;frame(0,confirm);CHECK(Confirmation().empty());
    fake::usable=true;fake::grounded=false;frame(0,confirm);CHECK(Confirmation().empty());
    fake::grounded=true;fake::area=17;frame(0,confirm);CHECK(Confirmation().empty());
    fake::area=16;frame(0,confirm);CHECK(Confirmation()=="a again to open chest");
    fake::keyFreeze=1;frame(0,confirm);CHECK(Confirmation().empty() && fake::opened==beforeIceChest);
    fake::keyFreeze=0;frame(0,confirm);CHECK(!Confirmation().empty());
    frame(0,confirm);CHECK(fake::opened==beforeIceChest+1 && fake::menu && fake::shared && !fake::debits);
    fake::chestKind=0;
    std::puts("PASS Crystal Cave chest needs thaw, grounded, usable and a fresh offer before a native event");
    for(int room:{18,19,20,21}) {
        begin();fake::area=8;fake::stationX=149;fake::piece=210;fake::towerRoom=room;
        fake::guestY=24;yyc::puzzle.x=second.x;fake::usable=true;
        const int beforeTrip=fake::trips;
        fake::towerGear=1;frame(0,confirm);CHECK(Confirmation().empty());
        fake::towerGear=0;fake::towerOffset=1;frame(0,confirm);CHECK(Confirmation().empty());
        fake::towerOffset=0;fake::towerSolved=true;frame(0,confirm);CHECK(Confirmation().empty());
        fake::towerSolved=false;fake::towerRoom=-4;frame(0,confirm);CHECK(Confirmation().empty());
        fake::towerRoom=room;frame(0,confirm);CHECK(Confirmation().find("hold a")!=std::string::npos);
        fake::towerRoom=room==21?18:room+1;
        frame(0,confirm);CHECK(!Confirmation().empty() && fake::trips==beforeTrip);
        fake::towerRoom=room;frame(0,confirm);CHECK(!Confirmation().empty() && fake::trips==beforeTrip);
        holdTravel(59);CHECK(fake::trips==beforeTrip+1 && !fake::debits);
        fake::piece=fake::changing=0;
    }
    std::puts("PASS four Galaxy tower destinations respect native gear, route and reward checks and re-confirm changes");
    for(int room:{18,19,20,21}) {
        begin();fake::area=room;fake::piece=211;fake::guestY=-12;
        const int beforeTrip=fake::trips;
        frame(0,confirm);CHECK(Confirmation().empty());
        fake::guestY=16;fake::usable=false;frame(0,confirm);CHECK(Confirmation().empty());
        fake::usable=true;frame(0,confirm);CHECK(Confirmation().find("hold a")!=std::string::npos);
        fake::galaxyReward=true;frame(0,confirm);CHECK(Confirmation().empty() && fake::trips==beforeTrip);
        fake::galaxyReward=false;frame(0,confirm);CHECK(!Confirmation().empty());
        holdTravel(59);CHECK(fake::trips==beforeTrip+1 && !fake::debits);
        fake::piece=fake::changing=0;
    }
    fake::guestY=0;
    std::puts("PASS P2 leads through four Galaxy return portals only from the front and with no reward chest pending");
    for(int room:{14,15,16,17,18,19,20,21}) {
        begin();fake::area=room;fake::chestKind=150;fake::chestSprite=1090;
        fake::usable=true;fake::grounded=false;
        const int beforeReward=fake::opened;
        frame(0,confirm);CHECK(Confirmation().empty());
        fake::grounded=true;frame(0,confirm);CHECK(Confirmation()=="a again   claim reward");
        fake::chestSprite=1001;frame(0,confirm);CHECK(Confirmation()=="a again   use 1 key");
        fake::chestSprite=1090;frame(0,confirm);CHECK(Confirmation()=="a again   claim reward");
        CHECK(fake::opened==beforeReward && !fake::menu);
        frame(0,confirm);frame(0,confirm);
        CHECK(fake::opened==beforeReward+1 && fake::menu && fake::shared && !fake::debits);
        fake::chestKind=0;fake::chestSprite=1001;
    }
    std::puts("PASS P2 confirms one landed blue reward through its native owner and re-confirms any change in key cost");
    fake::area=8;fake::chestKind=0;
    begin();
    fake::guestY=0; fake::animalGap=10; fake::animalAlpha=1;
    fake::blocker=-4; fake::usable=true;
    for(int object:{71,112,125,131,132}) {
        fake::piece=fake::payoutType=object;
        fake::payoutLength=2;fake::payout=1;fake::animalDelay=0;
        fake::animalDroid=false;fake::rangeMissing=fake::missingDelay=false;
        fake::wallet=100;fake::cooldown=0;
        yyc::puzzle.x=second.x+9;
        begin();fake::stationX=149;
        for(int i=0;i<5;++i) frame(0,0);
        fake::glyphs=0;coop::home::Config().hud=0;
        coop::couch_items::Draw(&second);CHECK(fake::glyphs==1);
        fake::nativeGlyph=true;
        coop::couch_items::Draw(&second);CHECK(fake::glyphs==1);
        fake::guestView=true;
        coop::couch_items::Draw(&second);CHECK(fake::glyphs==2);
        fake::guestView=false;
        fake::nativeGlyph=false;
        fake::animalDelay=50;fake::payout=-4;fake::cooldown=100;fake::wallet=0;
        coop::couch_items::Draw(&second);CHECK(fake::glyphs==2);
        coop::home::Config().hud=1;fake::piece=0;
    }
    fake::wallet=100;fake::cooldown=0;fake::animalDelay=0;
    CHECK(coop::couch::HostActionSprite(0x00990069) && coop::couch::HostActionSprite(0x00B73003));
    CHECK(coop::couch::HostActionSprite(0x00B11ABB) && coop::couch::HostActionSprite(0x00C14EB2));
    CHECK(!coop::couch::HostActionSprite(0x00E4FD77) && !coop::couch::HostActionSprite(0x00EA93CF));
    CHECK(!coop::couch::HostActionSprite(0x0098F943) && !coop::couch::HostActionSprite(0x00B737F4));
    std::puts("PASS P2 glyph defers on shared camera, draws on own split and disappears on stale stock, cooldown or price");
    for(int object:{112,125}) {
        begin();
        fake::piece=fake::payoutType=object;
        fake::payoutLength=2;
        fake::payout=object==112?-4:0;
        frame(0,confirm);
        CHECK(fake::notice==(object==112?"no catch yet":"bank is empty"));
        CHECK(HostStation(&yyc::collection));
        fake::payout=1;
        CHECK(!HostStation(&yyc::collection));
        fake::piece=0;
    }
    std::puts("PASS both owners reject empty banks and traps before native dispatch and permit a fresh payout");
    for(int owner:{1,2}) for(int object:{131,132}) {
        begin();
        fake::piece=object; fake::wallet=100;fake::charge=11;fake::cooldown=0;
        yyc::puzzle.x=owner==1?first.x:second.x;
        const int previousUses=fake::specials;
        auto start=[&]() {
            frame(owner==1?confirm:0,owner==2?confirm:0);
            if(owner==1) CHECK(HostStation(&yyc::puzzle));
        };
        auto hold=[&](int count) {
            auto h=report(confirm);h.pressed=0;
            while(count-->0) {
                fake::primary=owner==1?h:report(0);
                HostStep(&first);
                Tick(&first,&second,owner==2?h:report(0));
                if(TravelProgress()) Confirmation();
            }
        };
        start();hold(80);CHECK(fake::specials==previousUses);
        frame(0,0);
        start();CHECK(!Confirmation().empty());hold(30);
        if(object==131) fake::cooldown=100;
        else ++fake::charge;
        hold(32);CHECK(!TravelProgress() && fake::specials==previousUses);
        if(object==132) fake::wallet=1;
        start();CHECK(!TravelProgress() && fake::specials==previousUses);
        fake::wallet=100;fake::cooldown=0;
        frame(0,0);start();CHECK(!Confirmation().empty());hold(20);
        ++fake::epoch;hold(42);CHECK(!TravelProgress() && fake::specials==previousUses);
        frame(0,0);start();CHECK(!Confirmation().empty());hold(20);
        fake::blocker=333;hold(42);CHECK(!TravelProgress() && fake::specials==previousUses);
        fake::blocker=-4;
        frame(0,0);start();CHECK(!Confirmation().empty());hold(20);
        frame(confirm,confirm);CHECK(!TravelProgress() && fake::specials==previousUses);
        frame(0,0);start();
        CHECK(Confirmation().find(object==131?"shrine":"12 coins")!=std::string::npos);
        hold(58);CHECK(fake::specials==previousUses);
        hold(1);CHECK(fake::specials==previousUses+1 && fake::menu && fake::shared==(owner==2));
        CHECK(fake::wallet==(object==132?88:100) && fake::debits==0);
        frame(confirm,confirm);
        CHECK(fake::specials==previousUses+1);
        fake::piece=0;
    }
    std::puts("PASS both owners recheck price, wallet, shrine cooldown, focus epoch and walls, with exactly one native event");
    std::puts("PASS competing A, invisible warning and controller handoff cannot double-activate shared stations");
    begin();fake::piece=167;fake::stationX=149;yyc::puzzle.x=second.x+9;
    const int beetBefore=fake::specials;
    frame(0,confirm);CHECK(Confirmation().find("giant beet")!=std::string::npos);
    AgeOffer();frame(0,left);CHECK(BagOpen(2) && BookmarkBag(2).quickSkills);
    frame(0,cancel);frame(0,0);
    frame(0,confirm);CHECK(!Confirmation().empty());
    grid[3]={54,2};share[54]=1;coop::home::Data().energy=10;
    AgeOffer();frame(0,down);CHECK(fake::debits==1 && Confirmation().empty());
    frame(0,confirm);CHECK(!Confirmation().empty());
    fake::animalGap=19;frame(0,confirm);CHECK(Confirmation().empty() && fake::specials==beetBefore);
    fake::animalGap=10;frame(0,confirm);CHECK(!Confirmation().empty());frame(0,confirm);
    CHECK(fake::specials==beetBefore+1 && fake::shared);
    fake::piece=0;
    std::puts("PASS Giant Beet checks native reach and uses a visible two-tap handoff without a generic NPC row");
    std::puts("PASS expired offers immediately release both skill and meal shortcuts");
    begin();
    frame(0,cancel);
    auto creep=report(cancel);creep.pressed=0;creep.x=.12f;
    Tick(&first,&second,creep);
    auto releaseB=report(0);releaseB.released=cancel;
    Tick(&first,&second,releaseB);CHECK(!BagOpen(2));
    std::puts("PASS even light movement during a B tap cancels backpack opening");
    fake::piece=165;fake::guestY=22;fake::stationX=149;yyc::puzzle.x=second.x;
    frame(up,0);frame(0,confirm);
    CHECK(BagOpen(1) && !TravelProgress() && fake::notice=="close panels to travel");
    fake::guestY=0;fake::piece=0;
    std::puts("PASS P2 gets door feedback while P1 is browsing");
    begin();

    {
        fake::piece=71; fake::animalDelay=0; fake::animalGap=10; fake::animalAlpha=1;
        fake::animalDroid=false;fake::usable=true;fake::stationX=149;fake::guestY=0;
        yyc::puzzle.x=second.x+9;
        const int animalsBefore=fake::animalCalls;
        frame(0,confirm);
        CHECK(fake::animalCalls==animalsBefore+1);
        fake::piece=165;yyc::puzzle.x=first.x;fake::primary=report(confirm);
        CHECK(HostStation(&yyc::puzzle));
        CHECK(TravelProgress()>0);
        fake::piece=0;
    }
    {
        begin();fake::piece=79;fake::stationX=149;fake::animalDelay=0;
        yyc::puzzle.x=second.x+9;
        const int ac=fake::animalCalls;
        frame(up,0);frame(0,0);CHECK(BagOpen(1));
        frame(confirm,confirm);
        CHECK(fake::animalCalls==ac+1);
        fake::piece=0;
    }
    std::puts("PASS independent travel cooldown and unrelated pack input during pet activation");
    for(bool input:{false,true}) {
        begin();fake::stationX=149;
        fake::piece=0;fake::requestCount=1;fake::reqLength=0;fake::delayed=true;
        yyc::npc.x=second.x+9;
        frame(0,confirm);CHECK(!Confirmation().empty());
        frame(0,0);CHECK(!Confirmation().empty());frame(0,confirm);CHECK(!fake::shared && !fake::menu);
        fake::menu=true;
        frame(input?give:0,0);
        CHECK(fake::shared);
        fake::menu=false;fake::requestCount=0;fake::delayed=false;
    }
    {
        begin();fake::probeCrowd=true;fake::piece=fake::payoutType=125;
        fake::payoutLength=2;fake::payout=0;fake::stationX=second.x+24;
        frame(0,confirm);
        CHECK(craft::Active(2));
        std::puts("PASS delayed native dialogue retains guest control and empty bank yields to ready furnace");
        fake::probeCrowd=false;fake::piece=0;
    }
    {
        begin();fake::stationX=149;fake::piece=167;yyc::puzzle.x=second.x+9;
        frame(0,confirm);CHECK(!Confirmation().empty());
        auto walk=report(0);walk.x=.1f;
        Tick(&first,&second,walk);
        CHECK(Confirmation().empty());
        fake::piece=0;
    }
    {
        begin();fake::stationX=149;fake::piece=131;fake::cooldown=0;fake::usable=true;
        yyc::puzzle.x=second.x+9;
        frame(0,confirm);CHECK(!Confirmation().empty());frame(0,0);
        auto h=report(confirm);h.pressed=0;
        for(int i=0;i<70;++i) Tick(&first,&second,h);
        CHECK(!fake::menu);
        fake::piece=0;
    }
    {
        begin();fake::area=14;fake::piece=75;fake::keyOwner=-4;fake::keyFreeze=0;
        fake::keyUses=0;fake::usable=true;fake::stationX=149;yyc::puzzle.x=second.x+9;
        frame(up,0);CHECK(BagOpen(1));
        for(int i=0;i<5;++i) frame(0,0);
        fake::glyphs=0;coop::couch_items::Draw(&second);
        frame(0,confirm);
        CHECK(!fake::glyphs && Confirmation().empty());
        fake::area=8;fake::piece=0;
    }
    {
        begin();fake::stationX=149;fake::requestCount=1;fake::reqLength=4;
        yyc::npc.x=second.x+9;
        for(int i=0;i<5;++i) frame(0,0);
        fake::glyphs=0;coop::couch_items::Draw(&second);frame(0,confirm);
        CHECK(!fake::glyphs && !fake::notice.empty());
        fake::requestCount=0;fake::reqLength=0;
    }
    {
        begin();fake::piece=71;fake::animalDelay=0;fake::stationX=149;fake::animalGap=10;fake::guestY=0;
        yyc::puzzle.x=second.x;
        const int animalsBefore=fake::animalCalls;
        yyc::flock=true;frame(0,confirm);
        CHECK(fake::animalCalls==animalsBefore+1);
        yyc::flock=false;fake::piece=0;
    }
    {
        begin();fake::stationX=second.x+20;share[0]=6;
        frame(0,confirm);frame(0,0);CHECK(craft::Active(2));
        fake::blocker=333;
        frame(0,confirm);
        CHECK(fake::job==-4 && grid[0].amount==12);
        std::puts("PASS cooling animal yields to ready neighbour and new barrier blocks furnace spending");
        fake::blocker=-4;
    }
    {
        begin();fake::piece=75;fake::area=14;fake::keyOwner=-4;fake::keyFreeze=0;
        fake::stationX=149;fake::usable=true;yyc::puzzle.x=second.x+9;
        frame(0,0); // periodic focus is re-probed below
        for(int i=0;i<4;++i) frame(0,0);
        fake::glyphs=0;coop::couch_items::Draw(&second);
        const auto initial=fake::glyphs;
        fake::keyOwner=42;fake::glyphs=0;
        coop::couch_items::Draw(&second);frame(0,confirm);
        CHECK(initial>0 && !fake::glyphs && Confirmation().empty());
        fake::area=8;fake::piece=0;
    }
    begin();
    std::puts("PASS boss keys and unsupported NPC requests suppress unusable prompts");

    // Let both controllers page, filter and transfer while a synthetic player
    // spends or collects items. A controller operation never creates stock.
    unsigned seed=0x51984;
    auto randomWord=[&]() {seed=1664525u*seed+1013904223u;return seed>>8;};
    constexpr unsigned actions[]={0,up,down,left,right,confirm,give,couch_input::kLT,couch_input::kRT,
        XINPUT_GAMEPAD_LEFT_SHOULDER,XINPUT_GAMEPAD_RIGHT_SHOULDER,XINPUT_GAMEPAD_RIGHT_THUMB};
    grid={};share.clear();
    for(int idx=0;idx<40;++idx) grid[idx]={idx,1+int(randomWord()%1000)};
    inventory(1,up);inventory(2,up);
    for(int i=0;i<20000;++i) {
        int z=int(randomWord()%40);
        grid[z].amount=int(randomWord()%31);
        auto expected=grid;
        const int who=1+(randomWord()&1);
        for(int user : {who,3-who}) {
            inventory(user,actions[randomWord()%std::size(actions)]);
            CHECK(BagOpen(user));
            for(auto& row:share)
                CHECK(row.first>=0 && row.first<40 && row.second>=1 && row.second<=grid[row.first].amount);
        }
        for(int idx=0;idx<40;++idx)
            CHECK(grid[idx].id==expected[idx].id && grid[idx].amount==expected[idx].amount);
    }
    CHECK(!fake::debits);
    std::puts("PASS 20000 changing inventory frames and 40000 interleaved personal menu actions conserve all stock");
}
#endif
