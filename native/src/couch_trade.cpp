// Vault and market inventory Step handlers own both sides of their transfers.
// Read the live stock here. A full transaction goes through the original UI,
// never a sequence of synthetic RemoveItem, GainItem or currency writes.
#include "couch_trade.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>

namespace coop::couch_trade {
namespace {
using namespace yyc;
// Steam build 6160665. Both Create events initialize slot[i,0..2] and
// maxSlots. ItemCount reads vault columns 0/1. objMarket Other_13 fills
// column 2 with the unit price used by objMarketInventory Step_0.
constexpr int kSlots=0x7C4,kCapacity=0x639,kWallet=0x10C,kEmpty=-4;
constexpr int kRows=9;
enum class Kind { None,Vault,Market };
struct Row {
    int item=kEmpty,pack=-1;
    double count=0,price=-1;
    std::string label;
};
struct Target {
    int host=0,id=0,object=0;
    double x=0,y=0;
    Kind kind=Kind::None;
};
struct Panel : Target {
    int rows=0,selected=0,axis=0,tick=0;
    double coins=-1;
    std::array<Row,kRows> stock{};
};
Panel panels[2];
struct Mark { Target target; int row=0,item=kEmpty; };
Mark marks[2];

int Id(double v) {
    return v>0 && v<=(std::numeric_limits<int>::max)() && std::floor(v)==v ? int(v) : 0;
}
int Instance(CInstance* p) { return p?Id(GetBuiltinReal(p,va::YYVar_id)):0; }
Kind Identify(CInstance* target) {
    if(!target || IsDeactivated(target)) return Kind::None;
    RValue arg=Real(GetBuiltinReal(target,va::YYVar_object_index)),out{};
    if(!Id(arg.real)) return Kind::None;
    const auto name=CallBuiltin("object_get_name",target,1,&arg,&out)?ToString(out):"";
    Free(&out);
    if(arg.real==114 && name=="objVault") return Kind::Vault;
    return name=="objMarket"?Kind::Market:Kind::None;
}
bool Host(CInstance* first,int id) {
    return id>0 && first && FindInstance(id)==first && !IsDeactivated(first) &&
           GetBuiltinReal(first,va::YYVar_room)==kRoomGame;
}
bool Same(CInstance* target,const Target& ui) {
    return target && !IsDeactivated(target) && Instance(target)==ui.id &&
           GetBuiltinReal(target,va::YYVar_object_index)==ui.object &&
           GetBuiltinReal(target,va::YYVar_x)==ui.x && GetBuiltinReal(target,va::YYVar_y)==ui.y;
}
bool Near(CInstance* actor,const Target& ui) {
    return actor && std::hypot(GetBuiltinReal(actor,va::YYVar_x)-ui.x,
                               GetBuiltinReal(actor,va::YYVar_y)-ui.y)<=38.;
}

double Read(int id,int key,int index=kNoArrayIndex) {
    RValue cell{};
    const bool ok=index==kNoArrayIndex ? GetVar(id,key,&cell) : GetVarAt(id,key,index,&cell);
    const double n=ok && IsNumber(cell)?ToReal(cell):-1;
    Free(&cell);
    return std::isfinite(n)?n:-1;
}
bool Count(double n) { return n>=0 && n<=9007199254740991. && std::floor(n)==n; }
int Size(CInstance* first,RValue& slots,int row=-1) {
    RValue args[]={slots,Real(row)},out{};
    const auto fn=row<0?"array_height_2d":"array_length_2d";
    const int n=CallBuiltin(fn,first,row<0?1:2,args,&out) && IsNumber(out)?Id(ToReal(out)):0;
    Free(&out);
    return n;
}
bool ReadRows(CInstance* first,Panel& ui,RValue& slots,int n) {
    if(!GetVar(ui.id,kSlots,&slots) || (slots.kind&kKindMask)!=kArray) return false;
    const int rows=Size(first,slots);
    // Vault Create allocates all nine rows even before the slot upgrade.
    if(rows<n || rows>kRows) return false;
    for(int i=0;i<n;++i) {
        // A YYC read past the end of a row could grow that row.
        if(Size(first,slots,i)!=3) return false;
        const int base=i*kArray2dStride;
        const double item=Read(ui.id,kSlots,base),qty=Read(ui.id,kSlots,base+1);
        if(!Count(qty)) return false;
        if(item==kEmpty && qty==0) continue;
        if(!Count(item) || item>65535) return false;
        Row& r=ui.stock[i];
        r.item=int(item);
        r.count=qty;
        if(ui.kind==Kind::Market) {
            const double price=Read(ui.id,kSlots,base+2);
            if(Count(price) && price>0) r.price=price;
        }
    }
    return true;
}
void Refresh(CInstance* first,Panel& ui) {
    const int focused=ui.rows?ui.stock[ui.selected].item:kEmpty;
    ui.tick=0;
    ui.rows=0;
    ui.stock={};
    ui.coins=ui.kind==Kind::Market ? Read(ui.host,kWallet) : -1;
    const int n=Id(Read(ui.id,kCapacity));
    RValue slots{};
    const bool ok=(n==6 || n==9) && ReadRows(first,ui,slots,n);
    Free(&slots);
    // Never display a stale snapshot after a failed validation.
    if(!ok) { ui.stock={}; return; }
    ui.rows=n;
    ui.selected=(std::min)(ui.selected,n-1);
    // Keep the inspected item in focus when another player sorts or moves
    // the stack. A sold-out item leaves the cursor on the same slot.
    if(focused!=kEmpty && ui.stock[ui.selected].item!=focused) {
        for(int i=0;i<n;++i) if(ui.stock[i].item==focused) {ui.selected=i;break;}
    }
    std::map<int,int> bag;
    const bool known=couch_items::Backpack(first,bag);
    for(auto& row:ui.stock) if(row.item!=kEmpty) {
        // Label and DrawIcon bounds-check against the running Data.items table.
        row.label=couch_items::Label(first,row.item);
        if(known) row.pack=bag[row.item];
    }
}
std::string Amount(double n) { return Count(n)?std::to_string(static_cast<long long>(n)):"-"; }
} // namespace

bool Supports(CInstance* target) { return Identify(target)!=Kind::None; }
bool Active(int owner) { return (owner==1 || owner==2) && panels[owner-1].id>0; }
void Close(int owner) { if(Active(owner)) panels[owner-1]={}; }

bool Inspect(CInstance* first,CInstance* target,int owner) {
    if((owner!=1 && owner!=2) || !first || !target) return false;
    Panel ui;
    ui.host=Instance(first);
    ui.kind=Identify(target);
    if(!Host(first,ui.host) || ui.kind==Kind::None) return false;
    ui.id=Instance(target);
    ui.object=Id(GetBuiltinReal(target,va::YYVar_object_index));
    ui.x=GetBuiltinReal(target,va::YYVar_x);
    ui.y=GetBuiltinReal(target,va::YYVar_y);
    if(!ui.id || FindInstance(ui.id)!=target || !std::isfinite(ui.x) || !std::isfinite(ui.y) ||
       (owner==1 && !Near(first,ui))) return false;
    Refresh(first,ui);
    panels[owner-1]=ui;
    return true;
}

int Bookmark(int owner) {
    if(!Active(owner)) return -1;
    const auto& ui=panels[owner-1];
    marks[owner-1]={ui,ui.selected,ui.stock[ui.selected].item};
    return ui.id;
}

bool Resume(CInstance* first,CInstance* actor,int owner,int id) {
    if((owner!=1 && owner!=2) || id<=0 || Active(owner)) return false;
    const auto mark=marks[owner-1];
    marks[owner-1]={};
    auto* target=FindInstance(id);
    if(mark.target.id!=id || !Host(first,mark.target.host) || !Same(target,mark.target) ||
       !Near(actor,mark.target) || Identify(target)!=mark.target.kind || !Inspect(first,target,owner)) return false;
    auto& ui=panels[owner-1];
    if(mark.row<ui.rows && ui.stock[mark.row].item==mark.item) ui.selected=mark.row;
    else if(mark.item!=kEmpty) for(int i=0;i<ui.rows;++i) {
        if(ui.stock[i].item==mark.item) {ui.selected=i;break;}
    }
    return true;
}

bool Step(CInstance* first,CInstance* second,const couch_input::Pad& pad,int owner) {
    if(!Active(owner)) return false;
    auto& ui=panels[owner-1];
    CInstance* target=FindInstance(ui.id);
    if(!pad.connected || (pad.pressed&XINPUT_GAMEPAD_B) || !Host(first,ui.host) ||
       !Same(target,ui) || !Near(owner==1?first:second,ui) || couch_input::SharedMenu()) {
        Close(owner);
        return false;
    }
    // PanelButtons emits this edge only after a fresh, uninterrupted Y hold.
    // The full menu re-reads current funds, stock and capacity itself.
    if(pad.pressed==XINPUT_GAMEPAD_Y && pad.down==XINPUT_GAMEPAD_Y) {
        const bool open=Identify(target)==ui.kind && !couch_items::NativeUI(first);
        Close(owner);
        if(!open) return false;
        PerformEvent(target,first,kEvOther,kEvUser0+1);
        return true;
    }
    const int axis=pad.y>.55f?1:pad.y<-.55f?-1:0;
    int delta=int(bool(pad.pressed&XINPUT_GAMEPAD_DPAD_DOWN))-int(bool(pad.pressed&XINPUT_GAMEPAD_DPAD_UP));
    if(!delta && axis!=ui.axis) delta=axis;
    ui.axis=axis;
    if(++ui.tick>=15 || delta || pad.pressed==XINPUT_GAMEPAD_A) Refresh(first,ui);
    if(delta && ui.rows) ui.selected=(ui.selected+ui.rows+delta)%ui.rows;
    return false;
}

void Draw(CInstance* world,bool bottom,int owner) {
    if(!world || !Active(owner)) return;
    const auto& ui=panels[owner-1];
    const bool market=ui.kind==Kind::Market;
    const auto& config=home::Config();
    const bool nl=config.dutch!=0;
    const double w=gui::GuiWidth(),h=gui::GuiHeight();
    const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
    const double x=owner==1 ? (bottom && w>1.55*h ? .109*w : 24*s) : w-456*s;
    const double y=h*(bottom ? (owner==1 ? .25 : .75) : .5)-207*s;
    const int accent=home::Color(owner==1?config.color1:config.color2);
    const int gold=gui::Rgb(255,230,151),white=gui::kWhite;
    auto text=[&](double dx,double dy,const std::string& str,double scale,int colour,double width,bool right=false) {
        const double fit=(std::min)(scale,width/(18.*(std::max)(size_t(1),str.size())));
        gui::Text(x+dx*s,y+dy*s,str,fit*s,colour,right?gui::kAlignRight:gui::kAlignLeft);
    };
    gui::Box9(1266,5,{x,y,x+432*s,y+414*s},8,1.5*s);
    const auto title=std::string(owner==1?"p1 ":"p2 ")+(market?(nl?"markt":"market"):(nl?"kluis":"vault"));
    text(18,30,title,1.03,accent,182);
    if(market) text(414,30,(nl?"munten ":"coins ")+Amount(ui.coins),.83,gold,205,true);
    if(ui.rows) {
        text(20,59,nl?"voorwerp":"item",.67,gold,201);
        text(296,59,nl?"aantal":"qty",.67,gold,68,true);
        text(412,59,market?(nl?"prijs":"each"):(nl?"tas":"pack"),.67,gold,107,true);
        const int pitch=ui.rows==6?38:26;
        for(int i=0;i<ui.rows;++i) {
            const double cy=ui.rows==6?92.+pitch*i:85.+pitch*i;
            const auto& r=ui.stock[i];
            if(i==ui.selected) gui::Fill({x+12*s,y+(cy-12)*s,x+420*s,y+(cy+12)*s},accent,.23);
            if(r.item==kEmpty) {
                text(46,cy,nl?"leeg":"empty",.65,white,170);
                continue;
            }
            couch_items::DrawIcon(world,r.item,x+29*s,y+cy*s,21*s);
            text(46,cy,r.label,.73,white,176);
            text(296,cy,Amount(r.count),.73,white,68,true);
            text(412,cy,Amount(market?r.price:r.pack),.73,market?gold:white,108,true);
        }
        const auto& selected=ui.stock[ui.selected];
        if(selected.item!=kEmpty) {
            text(18,326,selected.label,.82,accent,245);
            text(414,326,(nl?"teamtas ":"team pack ")+Amount(selected.pack),.74,white,142,true);
        }
    } else text(18,180,nl?"voorraad onbekend":"stock unavailable",.89,white,395);
    text(18,355,nl?"omhoog/omlaag   a vernieuw   b terug":"up/down   a refresh   b back",.72,white,395);
    const auto full=market?(nl?"houd y   handel pauzeert beiden":"hold y   trade menu pauses both"):
                           (nl?"houd y   verplaatsen pauzeert":"hold y   transfers pause both");
    text(18,384,full,.72,gold,395);
}
}
