#include "party_seats.h"
// Each player reviews a separate quote against the same world and wallet.
#include "couch_land.h"
#include "couch_companion.h"
#include "couch_hold.h"
#include "couch_home.h"
#include "couch.h"
#include "puppet.h"
#include "gui.h"
#include "log.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace coop::couch_land {
namespace {
using namespace yyc;
constexpr int side=7, span=192, count=side*side;
constexpr int menu=228, sign=229, cost=0x139, coins=0x10c, biome=0xb4;
constexpr int selectX=0x79a, selectY=0x79b, selected=0x793;
constexpr uint32_t hasIsland=0x008427a0, canBuy=0x0083f650;
constexpr uint32_t mainZone=0x00834420, makeOffers=0x00df6040, spawnLand=0x00763750;
struct Price { double value=-1, region=-1; };
struct Quote {
    int tile=-1, player=-1;
    Price price{};
    int remaining=0;
    unsigned epoch=0;
    bool shown=false;
    int held=0;
    ConfirmHold clock;
    int device=-1;
};
enum class Notice { None, Locked, Funds, Changed, Fallback, Bought, Failed, Uncertain };
struct Panel {
    bool open=false;
    int tile=24, direction=0, repeat=0, warning=0, ticks=0;
    Notice notice=Notice::None;
    Quote quote{};
    int players[4]={-1,-1,-1,-1};
    double money=-1;
    std::array<bool,count> owned{};
};
Panel panels[2];
std::array<Price,count> prices{};
bool purchasing=false;
int pending=-1;
struct Pin { int tile=-1; ULONGLONG until=0; };
Pin pins[4];
#ifdef COUCH_FOUR
party::GuestBank couch_landpanelsSeats(panels[1]);
#endif
bool Valid(int owner) { return owner==1 || owner==2; }
bool World(CInstance* p) { return p && GetBuiltinReal(p,va::YYVar_room)==kRoomGame; }
int InstanceId(double value) {
    return value>0 && value<=(std::numeric_limits<int>::max)() && std::floor(value)==value ? int(value) : -1;
}
double Read(int id,int key) {
    RValue v{};
    v.kind=kUndefined;
    const double n=GetVar(id,key,&v) && IsNumber(v) ? ToReal(v) : -1;
    Free(&v);
    return std::isfinite(n)?n:-1;
}
// Never interpret an unavailable answer as an unowned island. A
// generated island and a rejected spawn need opposite wallet actions.
enum class Answer { Unknown, No, Yes };
Answer Query(CInstance* p,uint32_t fn,int tile=0) {
    RValue x=Real(tile%side),y=Real(tile/side),out{};
    out.kind=kUndefined;
    RValue* args[]={&x,&y};
    At<ScriptFn>(fn)(p,p,&out,fn==hasIsland?2:0,args);
    const double flag=IsNumber(out) || (out.kind & kKindMask)==kBool ? ToReal(out) : -1;
    Free(&out);
    return flag==1 ? Answer::Yes : flag==0 ? Answer::No : Answer::Unknown;
}
bool Check(CInstance* p,uint32_t fn,int tile=0) {
    return Query(p,fn,tile)==Answer::Yes;
}
double Wallet(int player) {
    const double value=Read(player,coins);
    return value<0 ? Read(player,coins) : value;
}
int Tile(CInstance* obj,bool centered=false) {
    if (!obj) return -1;
    const double x=GetBuiltinReal(obj,va::YYVar_x), y=GetBuiltinReal(obj,va::YYVar_y);
    if (!(x>=0 && y>=0 && x<side*span && y<side*span)) return -1;
    const int col=int(x)/span,row=int(y)/span;
    if (centered && (x!=col*span+span/2 || y!=row*span+span/2)) return -1;
    return row*side+col;
}
bool Adjacent(const Panel& ui,int i) {
    return !ui.owned[i] && ((i%side && ui.owned[i-1]) ||
        (i%side<side-1 && ui.owned[i+1]) || (i>=side && ui.owned[i-side]) ||
        (i<count-side && ui.owned[i+side]));
}
void Refresh(CInstance* p,Panel& ui) {
    ui.players[0]=Tile(p);
    ui.players[1]=Tile(puppet::Instance(couch::kPeer));
    if(party::Extended()) for(int i=2;i<=4;++i)
        ui.players[i-1]=party::Joined(i)?Tile(puppet::Instance(net::PeerId(i-1))):-1;
    const int player=InstanceId(GetBuiltinReal(p,va::YYVar_id));
    ui.money=player>0 && FindInstance(player)==p ? Read(player,coins) : -1;
    for (int i=0;i<count;++i) ui.owned[i]=Check(p,hasIsland,i);
}
// Only the explicitly opened full map may use existing sale signs.
int Signs(CInstance* p,int target,std::vector<int>* generated=nullptr) {
    const double n=CallReal(p,"instance_number",{double(sign)});
    if (!(n>=1 && n<=count*2 && std::floor(n)==n)) return -1;
    int match=-1;
    std::array<Price,count> seen{};
    std::array<bool,count> occupied{};
    bool valid=n<=count;
    for (int i=0;i<int(n);++i) {
        const int id=InstanceId(CallReal(p,"instance_find",{double(sign),double(i)}));
        auto* obj=id>0 ? FindInstance(id) : nullptr;
        if (!obj || GetBuiltinReal(obj,va::YYVar_object_index)!=sign) { valid=false; continue; }
        if (generated) generated->push_back(id);
        const int t=Tile(obj,true);
        if (t<0 || occupied[t]) { valid=false; continue; }
        occupied[t]=true;
        const double amount=Read(id,cost),region=Read(id,biome);
        if (!(amount>0 && amount<=999999999 && std::floor(amount)==amount &&
              region>=0 && region<=255 && std::floor(region)==region)) continue;
        seen[t]={amount,region};
        if (t==target) match=id;
    }
    if (!valid) return -1;
    prices=seen;
    return match;
}
// objPlayerMenu Other_11 builds the native signs from the current difficulty,
// skills, buff and biome. Its non-main-zone branch handles mouse purchases,
// so never run it there. Use an inert receiver for the selectedLand field.
// These instances live for a single call, never across a Step or Draw.
struct Offers {
    CInstance* first;
    int receiver=-1;
    std::vector<int> generated;
    explicit Offers(CInstance* p):first(p) {}
    Offers(const Offers&)=delete;
    Offers& operator=(const Offers&)=delete;
    int Get(int tile) {
        prices={};
        if (!World(first) || !Check(first,canBuy) || !Check(first,mainZone)) return -1;
        if (CallReal(first,"instance_number",{double(menu)})!=0 ||
            CallReal(first,"instance_number",{double(sign)})!=0) {
            Log("couch: native land menu or signs still active");
            return -1;
        }
        receiver=InstanceId(CallReal(first,"instance_create_depth",{0,0,0,object::objEmpty}));
        auto* temp=receiver>0 ? FindInstance(receiver) : nullptr;
        if (!temp || GetBuiltinReal(temp,va::YYVar_object_index)!=object::objEmpty) return -1;
        auto none=Real(kNoOne);
        SetVar(receiver,selected,&none);
        if (Read(receiver,selected)!=kNoOne) {
            Log("couch: land offer receiver unavailable");
            return -1;
        }
        At<EventFn>(makeOffers)(temp,temp);
        const int match=Signs(first,tile,&generated);
        if (tile>=0 && match<0) Log("couch: no valid land sign for tile %d among %d",tile,int(generated.size()));
        return match;
    }
    void Retire(int id,int type) {
        auto* o=id>0 ? FindInstance(id) : nullptr;
        // SpawnLand or SaveGame may have removed the host. A surviving
        // temporary instance can retire itself without touching that pointer.
        if (o && GetBuiltinReal(o,va::YYVar_object_index)==type)
            CallReal(o,"instance_destroy",{double(id)});
    }
    ~Offers() {
        for (int id:generated) Retire(id,sign);
        Retire(receiver,object::objEmpty);
    }
};
void Tell(Panel& ui,Notice n) {
    ui.notice=n;
    ui.warning=n==Notice::None ? 0 : 120;
    ui.quote={};
}
// The native sign updates the land feat after the purchase. Preserve the
// game's copy-on-write semantics and never grow an absent or short array.
void UpdateFeat(CInstance* first) {
    constexpr int unlocked=0x41a,progress=0x415,feat=77;
    constexpr uint32_t landsOwned=0x004ef1c0,writeElement=0x016b61f0;
    for (int slot:{unlocked,progress}) {
        auto* v=GlobalVar(slot);
        if (!v || (v->kind & kKindMask)!=kArray) return;
        auto array=*v;
        RValue size{};
        const bool ok=CallBuiltin("array_length_1d",first,1,&array,&size) &&
                      IsNumber(size) && ToReal(size)>feat;
        Free(&size);
        if (!ok) return;
    }
    const auto done=ArrayElement(GlobalVar(unlocked),feat);
    if (!(IsNumber(done) || (done.kind & kKindMask)==kBool) || ToReal(done)!=0) return;
    RValue n{};
    At<ScriptFn>(landsOwned)(first,first,&n,0,nullptr);
    const double owned=IsNumber(n) ? ToReal(n) : -1;
    Free(&n);
    if (!(owned>=1 && owned<=count)) return;
    using ArrayWrite=RValue*(__cdecl*)(RValue*,int);
    auto* entry=At<ArrayWrite>(writeElement)(GlobalVar(progress),feat);
    if (entry && IsNumber(*entry)) *entry=Real(owned*2.05);
}
void Review(CInstance* first,int owner,Panel& ui) {
    const int t=ui.tile,player=InstanceId(GetBuiltinReal(first,va::YYVar_id));
    const Quote previous=ui.quote;
    Tell(ui,Notice::None);
    if (player<0 || FindInstance(player)!=first || !ui.owned[24] ||
        !Adjacent(ui,t) || !Check(first,canBuy)) { Tell(ui,Notice::Locked); return; }
    Offers offers(first);
    const int id=offers.Get(t);
    auto* seller=id>0 ? FindInstance(id) : nullptr;
    if (!seller) {
        Tell(ui,Notice::Fallback);
        Log("couch: P%d land offer unavailable at tile %d, use Y for full map",party::Owner(owner),t);
        return;
    }
    const auto price=prices[t];
    ui.money=Read(player,coins);
    if (ui.money<price.value) { Tell(ui,Notice::Funds); return; }
    if (!previous.shown || previous.tile!=t || previous.player!=player ||
        previous.epoch!=couch_input::FocusEpoch() ||
        previous.price.value!=price.value || previous.price.region!=price.region) {
        if (previous.shown) Tell(ui,Notice::Changed);
        ui.quote={t,player,price,480,couch_input::FocusEpoch(),false};
        Log("couch: P%d land quote tile %d price %.0f balance %.2f",party::Owner(owner),t,price.value,ui.money);
        return;
    }
    // Both controllers run on the game thread. Recheck the whole border and
    // balance after the generator, then invalidate both quotes on success.
    Refresh(first,ui);
    const double before=ui.money,after=before-price.value;
    if (!ui.owned[24] || !Adjacent(ui,t) || !Check(first,canBuy) || !Check(first,mainZone) ||
        FindInstance(id)!=seller || Tile(seller,true)!=t || Read(id,cost)!=price.value ||
        Read(id,biome)!=price.region || FindInstance(player)!=first ||
        CallReal(first,"instance_number",{double(menu)})!=0) { Tell(ui,Notice::Locked); return; }
    if (!(after>=0 && after<before)) { Tell(ui,Notice::Funds); return; }
    if (Query(first,hasIsland,t)!=Answer::No || FindInstance(player)!=first ||
        !World(first) || FindInstance(id)!=seller || Wallet(player)!=before) {
        Tell(ui,Notice::Changed);
        return;
    }
    auto balance=Real(after);
    SetVar(player,coins,&balance);
    if (FindInstance(player)!=first || !World(first)) { Reset(); return; }
    const double paid=Wallet(player);
    if (paid!=after) {
        Tell(ui,paid==before ? Notice::Failed : Notice::Uncertain);
        Log("couch: unconfirmed land debit for tile %d, wallet %.2f",t,paid);
        return;
    }
    if (FindInstance(id)!=seller || Tile(seller,true)!=t || Read(id,cost)!=price.value ||
        Read(id,biome)!=price.region) {
        // No spawn was attempted. The same host still owns this debit.
        auto restore=Real(before);
        SetVar(player,coins,&restore);
        Tell(ui,Wallet(player)==before ? Notice::Changed : Notice::Uncertain);
        return;
    }
    RValue x=Real(span/2+span*(t%side)),y=Real(span/2+span*(t/side)),region=Real(price.region);
    RValue* args[]={&x,&y,&region};
    RValue out{};
    At<ScriptFn>(spawnLand)(seller,seller,&out,3,args);
    Free(&out);
    // Both scripts can trigger other events. Never read a destroyed player,
    // refund into a different world, or pass a retired sign back to the game.
    const auto stillHere=[&]() {
        if (FindInstance(player)==first && World(first)) return true;
        Log("couch: world or host changed during purchase of tile %d",t);
        Reset();
        return false;
    };
    if (!stillHere()) return;
    auto owned=Query(first,hasIsland,t);
    if (!stillHere()) return;
    if (owned==Answer::Unknown) {
        owned=Query(first,hasIsland,t);
        if (!stillHere()) return;
    }
    if (owned!=Answer::Yes) {
        // Only a definite failure warrants a refund. Keep unrelated coin
        // changes made by synchronous game callbacks during spawning.
        const double current=Wallet(player);
        const double refund=current==after ? before : current+price.value;
        bool restored=false;
        if (owned==Answer::No && current>=0 && std::isfinite(refund) && refund>current) {
            auto restore=Real(refund);
            SetVar(player,coins,&restore);
            if (!stillHere()) return;
            restored=Wallet(player)==refund;
        }
        ui.money=Wallet(player);
        Tell(ui,restored ? Notice::Failed : Notice::Uncertain);
        Log("couch: land ownership not confirmed at tile %d, wallet %.2f",t,ui.money);
        return;
    }
    UpdateFeat(first);
    if (!stillHere()) return;
    auto* context=FindInstance(id);
    if (context!=seller || GetBuiltinReal(context,va::YYVar_object_index)!=sign || Tile(context,true)!=t)
        context=first;
    RValue saved{};
    At<ScriptFn>(va::Script_SaveGame)(context,context,&saved,0,nullptr);
    Free(&saved);
    if (!stillHere()) return;
    for (auto& panel:panels) if (panel.open) {
        if (panel.quote.tile>=0) Tell(panel,Notice::Changed);
        Refresh(first,panel);
    }
    prices={};
    Tell(ui,Notice::Bought);
    Log("couch: P%d bought land tile %d price %.0f wallet %.2f -> %.2f",party::Owner(owner),t,price.value,before,ui.money);
}
std::string Amount(double n) {
    if (!(n>=0)) return "?";
    if (n>999999999.) return "999m+";
    return std::to_string(int(n));
}
} // namespace

bool Active(int owner) { return Valid(owner) && panels[owner-1].open; }
void Close(int owner) { if (Valid(owner)) panels[owner-1]={}; }
void Reset() { Close(1); Close(2); prices={}; pending=-1; for(auto& pin:pins) pin={}; }
static int PinAt(int seat) {
    const auto& pin=pins[seat-1];
    return GetTickCount64()<pin.until ? pin.tile : -1;
}
int Marker(int owner) {
    return Valid(owner)?PinAt(party::Owner(owner)):-1;
}
bool ToggleMarker(int owner,int tile) {
    if(!Valid(owner) || tile<0 || tile>=count) return false;
    auto& pin=pins[party::Owner(owner)-1];
    if(Marker(owner)==tile) pin={};
    else {
        pin={tile,GetTickCount64()+30000};
#ifdef COUCH_FOUR
        if(party::Extended()) {
            const int author=party::Owner(owner);
            // Notify resolves lane 2 through the current guest. Send the
            // real seat number in the text, even when P2 has disconnected.
            const auto message="player "+std::to_string(author)+" marked an island";
            party::Scope primary(2);
            for(int seat=1;seat<=4;++seat)
                if(seat!=author && party::Joined(seat)) home::Notify(message,seat);
        } else
#endif
        home::Notify(owner==1?"p1 marked an island":"p2 marked an island",3-owner);
    }
    Log("couch: P%d island marker %d",party::Owner(owner),pin.tile);
    return pin.tile>=0;
}
void Observe(CInstance* first) { if (World(first)) Signs(first,-1); }

bool Open(CInstance* first,int owner) {
    pending=-1;
    if (!Valid(owner) || !World(first) || purchasing) return false;
    Close(owner);
    if (!Check(first,canBuy)) {
        home::Notify("land unavailable",owner);
        return false;
    }
    auto& ui=panels[owner-1];
    Refresh(first,ui);
    if (!ui.owned[24]) return false;
    Offers(first).Get(-1);
    ui.open=true;
    if (ui.players[party::Owner(owner)-1]>=0) ui.tile=ui.players[party::Owner(owner)-1];
    Log("couch: P%d land preview at %d,%d",party::Owner(owner),ui.tile%side,ui.tile/side);
    // Trace only displayed, adjacent offers. Reading the map must never
    // open a review or trigger a purchase.
    if(ui.money>=0 && std::isfinite(ui.money)) for(int i=0;i<count;++i) {
        const auto price=prices[i].value;
        if(Adjacent(ui,i) && price>0 && std::isfinite(price))
            Log("couch: P%d land offer %d,%d price=%.9g coins=%.9g",party::Owner(owner),
                i%side,i/side,double(price),double(ui.money));
    }
    return true;
}

int Selection(int owner) { return Active(owner)?panels[owner-1].tile:-1; }
bool Resume(CInstance* first,int owner,int tile) {
    if(tile<0 || tile>=count || !Open(first,owner)) return false;
    panels[owner-1].tile=tile;
    return true;
}

bool Step(CInstance* first,const couch_input::Pad& pad,int owner) {
    if (!Active(owner) || purchasing) return false;
    auto& ui=panels[owner-1];
    if (!World(first) || !pad.connected) {
        Close(owner);
        return false;
    }
    if (pad.pressed & XINPUT_GAMEPAD_B) {
        if (ui.quote.tile>=0) Tell(ui,Notice::None);
        else Close(owner);
        return false;
    }
    if (pad.pressed & XINPUT_GAMEPAD_RIGHT_THUMB) {
        Tell(ui,Notice::None);
        ToggleMarker(owner,ui.tile);
        return false;
    }
    if (pad.pressed & XINPUT_GAMEPAD_Y) {
        Tell(ui,Notice::None);
        Refresh(first,ui);
        if (!Check(first,canBuy)) { Tell(ui,Notice::Locked); return false; }
        pending=Adjacent(ui,ui.tile) ? ui.tile : -1;
        return true;
    }
    const bool a=(pad.pressed & XINPUT_GAMEPAD_A)!=0;
    if (++ui.ticks%30==0 || a) Refresh(first,ui);
    if (ui.warning && --ui.warning==0) ui.notice=Notice::None;
    if (ui.quote.remaining && (--ui.quote.remaining==0 || ui.quote.epoch!=couch_input::FocusEpoch() ||
        !Adjacent(ui,ui.tile))) Tell(ui,Notice::None);
    const unsigned d=pad.down | pad.pressed;
    int dir=0;
    if (d & XINPUT_GAMEPAD_DPAD_LEFT) dir=-1;
    else if (d & XINPUT_GAMEPAD_DPAD_RIGHT) dir=1;
    else if (d & XINPUT_GAMEPAD_DPAD_UP) dir=-side;
    else if (d & XINPUT_GAMEPAD_DPAD_DOWN) dir=side;
    else if (std::abs(pad.x)>std::abs(pad.y)) dir=pad.x<-.6?-1:pad.x>.6?1:0;
    else dir=pad.y<-.6?-side:pad.y>.6?side:0;
    if (dir!=ui.direction) { ui.direction=dir; ui.repeat=0; }
    if (dir && !ui.repeat) {
        const int t=ui.tile+dir;
        if (t>=0 && t<count && (std::abs(dir)==side || t/side==ui.tile/side)) ui.tile=t;
        ui.repeat=20;
        Tell(ui,Notice::None);
        return false;
    }
    if (ui.repeat) --ui.repeat;
    // A quote can be inspected with a tap, but payment requires a
    // continuous one-second hold on that exact visible offer.
    auto& q=ui.quote;
    const bool moving=(std::max)({std::abs(pad.x),std::abs(pad.y),std::abs(pad.rx),std::abs(pad.ry)})>.45f;
    if(dir || moving || pad.down!=XINPUT_GAMEPAD_A || (pad.pressed & ~XINPUT_GAMEPAD_A) ||
       (q.held && q.device!=pad.slot)) {
        q.held=0;
        return false;
    }
    if(a && q.tile<0) {
        purchasing=true;
        Review(first,owner,ui);
        purchasing=false;
        if(q.tile<0) return false;
    } else if(!q.shown || q.tile!=ui.tile || (!q.held && !a)) {
        q.held=0;
        return false;
    }
    if(a) { q.held=0; q.device=pad.slot; }
    const int before=q.held;
    q.held=q.clock.Step(before);
    if(q.held>0) {
        const std::string square={char('a'+q.tile%side),char('1'+q.tile/side)};
        if(!home::Decision(owner,"land "+square+"  "+Amount(q.price.value)+" coins",q.held,60,before)) {
            q.held=0;
            return false;
        }
    }
    if(q.held>=60) {
        purchasing=true;
        Review(first,owner,ui);
        // The purchase can expose new adjacent offers and change the
        // prices of existing ones after the review's signs are retired.
        if(ui.open && ui.notice==Notice::Bought) Offers(first).Get(-1);
        purchasing=false;
    } else if(home::requireDecisionDraw) {
        // The partner warning and the buyer's own quote must both have
        // reached the preceding frame. Consume this draw exactly once.
        q.shown=false;
    }
    return false;
}

void FocusSign(CInstance* first) {
    const int t=pending;
    pending=-1;
    if (!World(first)) return;
    const int id=Signs(first,t);
    if (t<0 || id<0 || CallReal(first,"instance_number",{double(menu)})!=1) return;
    const int mid=int(CallReal(first,"instance_find",{double(menu),0}));
    auto* m=FindInstance(mid);
    if (!m || GetBuiltinReal(m,va::YYVar_object_index)!=menu ||
        !Check(first,canBuy) || Query(first,hasIsland,t)!=Answer::No) return;
    // The game's initial cursor is over the central island. Its selectedLand
    // can still be noone. Full map focus never confirms a purchase.
    const auto valid=[](double n) {
        return n>=span/2 && n<span*side && std::fmod(n-span/2,span)==0;
    };
    if (!valid(Read(mid,selectX)) || !valid(Read(mid,selectY))) return;
    RValue x=Real(span/2+span*(t%side)),y=Real(span/2+span*(t/side)),s=Real(id);
    SetVar(mid,selectX,&x);
    SetVar(mid,selectY,&y);
    SetVar(mid,selected,&s);
    Log("couch: focused land sign %d at %d,%d",id,t%side,t/side);
}

void Draw(int owner,bool bottom) {
    if (!Active(owner)) return;
    auto& ui=panels[owner-1];
    const auto& cfg=home::Config();
    const double w=gui::GuiWidth(),h=gui::GuiHeight();
    const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
    const double x=owner==1 ? (bottom && w>1.55*h ? .109*w : 24*s) : w-456*s,y=h*(bottom?(owner==1?.25:.75):.5)-207*s;
    const int accent=home::Color(owner==1?cfg.color1:cfg.color2);
    const int gold=gui::Rgb(255,230,151),white=gui::kWhite;
    const int soft=gui::Rgb(177,197,217),red=gui::Rgb(255,154,151);
    const int land=gui::Rgb(60,147,123),edge=gui::Rgb(178,132,62),sea=gui::Rgb(36,65,95);
    auto box=[&](int dx,int dy,int width,int height,int colour) {
        gui::Fill({x+dx*s,y+dy*s,x+(dx+width)*s,y+(dy+height)*s},colour,.98);
    };
    auto text=[&](int dx,int dy,const std::string& str,double scale,int colour,int align=gui::kAlignLeft) {
        gui::Text(x+dx*s,y+dy*s,str,scale*s,colour,align);
    };
    gui::PersonalPanel({x,y,x+432*s,y+414*s},s);
    text(18,27,std::string(owner==1?"p1 ":"p2 ")+"buy land",1.,accent);
    const bool review=ui.quote.tile==ui.tile;
    text(414,27,review?"b cancel":"b back",.8,white,gui::kAlignRight);
    box(10,49,412,36,gui::Rgb(37,34,48));
    text(18,67,"shared coins",.8,soft);
    text(414,67,Amount(ui.money),.9,gold,gui::kAlignRight);
    for (int i=0;i<count;++i) {
        const int left=20+34*(i%side),top=102+34*(i/side);
        const int colour=ui.owned[i]?land:Adjacent(ui,i)?edge:sea;
        box(left,top,30,30,colour);
        if(i==ui.tile) {
            box(left-2,top-2,34,34,white);
            box(left+2,top+2,26,26,gui::Rgb(7,15,28));
            box(left+6,top+6,18,18,colour);
        }
        if(party::Extended()){
            for(int n=0;n<4;++n) if(party::Joined(n+1)) {
                const int tint=home::Color(party::ColorIndex(n+1,cfg.color1,cfg.color2));
                const int pos=left+1+7*n;
                if(PinAt(n+1)==i){
                    box(pos,top+22,7,7,gui::Rgb(7,15,28));
                    box(pos+1,top+23,5,5,tint);
                }
                if(ui.players[n]==i){
                    box(pos,top+7,7,13,gui::Rgb(9,24,43));
                    box(pos+1,top+9,5,9,tint);
                }
            }
            continue;
        }
        for(int n=0;n<2;++n) if(Marker(n+1)==i) {
            box(left+1+14*n,top+22,14,7,gui::Rgb(7,15,28));
            box(left+3+14*n,top+23,10,5,home::Color(n?cfg.color2:cfg.color1));
        }
        for (int n=0;n<2;++n) if (ui.players[n]==i) {
            const int pos=left+3+13*n;
            box(pos,top+9,11,12,gui::Rgb(9,24,43));
            box(pos+2,top+11,7,8,home::Color(n?cfg.color2:cfg.color1));
        }
    }
    auto key=[&](int cy,int colour,const char* label) {
        box(271,cy-7,14,14,colour);
        text(294,cy,label,.72,soft);
    };
    key(116,land,"owned");
    key(149,edge,"adjacent");
    key(182,sea,"distant");
    if(party::Extended()){
        for(int n=0;n<4;++n) if(party::Joined(n+1)){
            const std::string number(1,char('1'+n));
            text(271+n*36,219,number,.88,home::Color(party::ColorIndex(n+1,cfg.color1,cfg.color2)));
        }
    } else {
        text(271,219,"p1",.85,home::Color(cfg.color1));
        text(344,219,"p2",.85,home::Color(cfg.color2));
    }
    box(271,241,140,2,gui::Rgb(46,66,92));
    const bool offer=Adjacent(ui,ui.tile);
    const double price=review ? ui.quote.price.value : prices[ui.tile].value;
    if (offer && price>=0) {
        text(271,270,review?"cost":"last price",.69,soft);
        text(271,305,Amount(price),.84,ui.money>=0 && ui.money<price?red:gold);
    } else if (offer) {
        text(271,270,"a to check",.73,gold);
        text(271,301,"price",.73,gold);
    } else {
        const bool mine=ui.owned[ui.tile];
        text(271,287,mine?"owned":"distant",.76,ui.warning?red:soft);
    }
    box(10,355,412,49,gui::Rgb(26,42,63));
    const std::string square={char('a'+ui.tile%side),char('1'+ui.tile/side)};
    if(review && ui.quote.held>0) box(12,348,408*ui.quote.held/60,5,accent);
    text(18,368,(review?"hold a buy ":"a review ")+square,.82,
         offer?accent:ui.warning?red:soft);
    if(party::Owner(owner)<3) text(414,368,"hold y map",.8,white,gui::kAlignRight);
    const char* message=nullptr;
    switch (ui.notice) {
    case Notice::Locked: message="land unavailable"; break;
    case Notice::Funds: message="not enough coins"; break;
    case Notice::Changed: message="price or map changed"; break;
    case Notice::Fallback: message="hold y to buy"; break;
    case Notice::Bought: message="land purchased"; break;
    case Notice::Uncertain: message="check map and coins"; break;
    case Notice::Failed: message="purchase failed"; break;
    default: break;
    }
    if (message) text(18,392,message,.66,ui.notice==Notice::Bought?gold:red);
    else if (review) {
        if (ui.money<price) text(18,392,"not enough coins",.68,red);
        else text(18,392,("left ")+Amount(ui.money-price),.72,gold);
    } else text(18,392,Marker(owner)==ui.tile?"r3 clear":"r3 mark",.72,accent);
    // Give a purchase warning the entire line, including long prices.
    if(!message && !review) {
        const char* hint=party::Owner(owner)>2?"p1/p2 full menu":
                         party::Extended()?"hold y pauses all":"hold y pauses both";
        text(414,392,hint,.67,soft,gui::kAlignRight);
    }
    // Never charge for a quote that failed to reach this player's screen.
    if (review && offer && s>0) ui.quote.shown=true;
}
} // namespace coop::couch_land

namespace coop::couch_land {
void PhoneRows(companion::Journal& out) {
#ifdef COUCH_FOUR
    for(int s=1;s<=4;s++) {
        if(!party::Joined(s)) continue;
        const int cur=party::Seat();
        const auto& ui=s==1?panels[0]:s==cur?panels[1]:
            std::get<Panel>(couch_landpanelsSeats.stored[(s==2?cur:s)-3]);
        if(!ui.open) continue;
        for(int t=0;t<count;t++) {
            const auto tile=std::string(1,char('a'+t%side))+std::to_string(1+t/side);
            std::string info=ui.owned[t]?"owned":Adjacent(ui,t)?"adjacent":"distant";
            if(Adjacent(ui,t) && prices[t].value>=0) info+="   last price "+Amount(prices[t].value)+" C";
            out.lands.push_back({s,-1,"island "+tile,info,tile});
        }
    }
#endif
}
}
