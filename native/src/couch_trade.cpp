#include "party_seats.h"
#include "couch_stations.h"
// Private Vault/Market menus. Only the game thread can commit a transfer.
// Read the live cells again on confirmation, then apply one player's changes
// before another controller can consume the same stock.
#include "couch_trade.h"
#include "couch_filter.h"
#include "couch_hold.h"
#include "couch.h"
#include "puppet.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#include "log.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <vector>

namespace coop::couch_trade {
namespace {
using namespace yyc;
// Steam build 6160665. Both Create events initialize slot[i,0..2] and
// maxSlots. ItemCount reads vault columns 0/1. objMarket Other_13 fills
// column 2 with the unit price used by objMarketInventory Step_0.
constexpr int kSlots=0x7C4,kCapacity=0x639,kCoinGain=0x10B,kWallet=0x10C,kEmpty=-4;
constexpr int kRows=9,kMaxCount=1000000000,kInventory=0x5A4,kBagSize=0x5A6;
constexpr int kSelectedTool=0x89C;
constexpr uint32_t kHasSpace=0x006AA0F0,kGain=0x006AC690,kSell=0x006BA220,
    kEvent=0x0069BFC0,kToolbarRefresh=0x00701640,kPinned=0x00830D10,
    kHasSkill=0x00838BD0,kHasBuff=0x00838D80,kToolSelected=0x007047B0,kItemGet=0x006C5F10;
enum class Kind { None,Vault,Market };
struct Row {
    int item=kEmpty,pack=-1;
    double count=0,price=-1;
    std::string label;
    int reserved=kEmpty,destination=-1,destinationItem=kEmpty;
    double stored=0,coinGain=-1;
};
struct Order {
    int meter=0,device=-1,index=-1,qty=0,seat=0;
    unsigned epoch=0,generation=0;
    Row row;
    ConfirmHold hold;
};
struct Target {
    int host=0,id=0,object=0;
    double x=0,y=0;
    Kind kind=Kind::None;
};
constexpr int kVault=114,kScanLimit=96,kPerPage=6;
struct Location {
    std::string island;
    double count;
    bool here;
};
struct Search {
    int item=kEmpty,page=0;
    std::string label;
    std::vector<Location> hits;
    double total=-1;
    int Pages() const { return (std::max)(1,(int(hits.size())+kPerPage-1)/kPerPage); }
};
struct Panel : Target {
    int rows=0,selected=0,axis=0,tick=0;
    double coins=-1;
    std::vector<Row> stock=std::vector<Row>(kRows);
    int quantity=1;
    bool pack=false,loaded=false;
    ULONGLONG presented=0;
    Order order;
    std::string feedback;
    int notice=0;
    Search search;
    catalogue::Tabs tabs;
    bool Filter(){
        return tabs.Filter(rows,selected,[&](int i) {
            if(tabs.mode==catalogue::Tabs::All) return true;
            const auto& item=stock[i];
            if(item.item==kEmpty || item.count<1) return false;
            const bool market=kind==Kind::Market;
            if(pack) return (market?item.price>0:item.destination>=0)==(tabs.mode==catalogue::Tabs::Ready);
            if(market?(coins<0 || item.price<=0):item.pack<0) return false;
            const bool yes=market?coins>=item.price:item.pack>0;
            return yes==(tabs.mode==catalogue::Tabs::Ready);
        });
    }
};
Panel panels[2];
struct Mark { Target target; int row=0,item=kEmpty; catalogue::Tabs tabs; bool pack=false; };
Mark marks[2];
#ifdef COUCH_FOUR
party::GuestBank couch_tradepanelsSeats(panels[1],marks[1]);
#endif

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
    const auto* entry=stations::Match(int(arg.real),name);
    if(!entry || entry->route!=stations::Route::Trade) return Kind::None;
    return entry->object==kVault?Kind::Vault:Kind::Market;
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
    return stations::Reachable(actor,ui.id,ui.x,ui.y);
}

double Read(int id,int key,int index=kNoArrayIndex) {
    RValue cell{};
    const bool ok=index==kNoArrayIndex ? GetVar(id,key,&cell) : GetVarAt(id,key,index,&cell);
    const double n=ok && IsNumber(cell)?ToReal(cell):-1;
    Free(&cell);
    return std::isfinite(n)?n:-1;
}
bool Count(double n) { return n>=0 && n<=9007199254740991. && std::floor(n)==n; }
bool Money(double n) {return n>=0 && n<=9007199254740991.;}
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
        Row& r=ui.stock[i];
        if(ui.kind==Kind::Vault) {
            // Column 2 stores an item ID or noone. Empty reserved slots
            // must retain that ID, including on the last withdrawal.
            const double assigned=Read(ui.id,kSlots,base+2);
            if(assigned!=kEmpty && (!Count(assigned) || assigned>65535)) return false;
            r.reserved=int(assigned);
        }
        if(item==kEmpty && qty==0) continue;
        if(!Count(item) || item>65535) return false;
        r.item=int(item);
        r.count=qty;
        if(ui.kind==Kind::Market) {
            const double price=Read(ui.id,kSlots,base+2);
            if(Count(price) && price>0) r.price=price;
        }
    }
    return true;
}
bool Load(CInstance* first,Panel& ui) {
    const int n=Id(Read(ui.id,kCapacity));
    RValue slots{};
    const bool ok=(n==6 || n==9) && ReadRows(first,ui,slots,n);
    Free(&slots);
    if(ok) ui.rows=n;
    return ok;
}
// Search only active vaults. Retain plain display data, never remote
// instances, menus, or transfer targets. Discard a partial or duplicate scan.
void Locate(CInstance* first,Panel& ui) {
    auto& query=ui.search;
    query.hits.clear();
    query.total=-1;
    ui.tick=0;
    const int n=Id(CallReal(first,"instance_number",{kVault}));
    if(n<=0 || n>kScanLimit) return;
    std::vector<Location> hits;
    std::set<int> seen;
    double total=0;
    for(int i=0;i<n;++i) {
        const int id=Id(CallReal(first,"instance_find",{kVault,double(i)}));
        if(!id || !seen.insert(id).second) return;
        auto* vault=FindInstance(id);
        if(Identify(vault)!=Kind::Vault || Instance(vault)!=id) return;
        Panel data;
        data.kind=Kind::Vault;
        data.id=id;
        if(!Load(first,data)) return;
        double stored=0;
        for(const auto& row:data.stock) if(row.item==query.item) {
            if(row.count>9007199254740991.-stored) return;
            stored+=row.count;
        }
        if(stored<=0) continue;
        if(stored>9007199254740991.-total) return;
        total+=stored;
        // Same 7-by-7 overworld and tile size as the land map.
        const double x=GetBuiltinReal(vault,va::YYVar_x),y=GetBuiltinReal(vault,va::YYVar_y);
        std::string code="?";
        if(x>=0 && y>=0 && x<7*192 && y<7*192) code={char('a'+int(x)/192),char('1'+int(y)/192)};
        hits.push_back({code,stored,id==ui.id});
    }
    if(!seen.count(ui.id) || CallReal(first,"instance_number",{kVault})!=n) return;
    std::stable_sort(hits.begin(),hits.end(),[](const auto& a,const auto& b) {
        return a.here!=b.here?a.here:a.island<b.island;
    });
    query.hits=std::move(hits);
    query.total=total;
    query.page=(std::min)(query.page,query.Pages()-1);
}
int Limit(const Row& r) {
    return r.item!=kEmpty && r.count>0?int((std::min)(r.count,1000000000.)):1;
}
int Affordable(const Row& r,double coins) {
    if(!Money(coins) || !Count(r.price) || r.price<=0 || r.count<1) return 1;
    const auto n=static_cast<long long>(coins)/static_cast<long long>(r.price);
    return int(std::clamp<long long>(n,1,Limit(r)));
}
double Script(CInstance* first,uint32_t fn,int item=-1,int qty=-1) {
    RValue i=Real(item),n=Real(qty),out{};
    RValue* args[]={&i,&n};
    At<ScriptFn>(fn)(first,first,&out,item<0?0:qty<0?1:2,args);
    double v=IsNumber(out) || (out.kind&kKindMask)==kBool?ToReal(out):-1;
    Free(&out);
    return v;
}
// Validate the ID against the running item table before calling a script.
// ItemGet can grow an array if passed an out-of-range index.
struct Items {
    CInstance* first;
    RValue table{};
    int size=0;
    bool buff=false,gems=false,crafted=false;
    int Length(RValue& array) const {
        RValue out{};
        int n=(array.kind&kKindMask)==kArray && CallBuiltin("array_length_1d",first,1,&array,&out)
            && IsNumber(out)?Id(ToReal(out)):0;
        Free(&out);
        return n<=65536?n:0;
    }
    explicit Items(CInstance* p,bool selling):first(p) {
        if(selling) {
            buff=Script(first,kHasBuff,20)>.5;
            gems=Script(first,kHasSkill,12)>.5;
            crafted=Script(first,kHasSkill,29)>.5;
        }
        const int id=Id(CallReal(first,"instance_find",{2,0}));
        if(id && GetVar(id,0x5CC,&table)) size=Length(table);
    }
    ~Items(){Free(&table);}
    double Price(int item) {
        if(item<0 || item>=size) return -1;
        auto row=ArrayElement(&table,item);
        if(Length(row)<8) return -1;
        const auto value=ArrayElement(&row,3);
        double price=IsNumber(value)?ToReal(value):-1;
        // SellItem lines 6-15. It rounds up once per batch after applying
        // all multipliers. This is a quote only. The game pays the sale.
        if(buff) price*=1.8;
        if(gems && item>=31 && item<=34) price+=price*20/100;
        // SellItem 0x6BAA5A asks ItemGet(item,7), not Data.items[item][7].
        // Field 7 has its own computed fallback at 0x6C75F5, even for
        // raw materials like Stone. Apply the bonus before batch rounding.
        if(crafted && Script(first,kItemGet,item,7)>0) price+=price*25/100;
        return Money(price)?price:-1;
    }
};
int Destination(const Panel& ui,int item) {
    // Prefer a stack, then a slot reserved for this item, then a free slot.
    int reserved=-1,empty=-1;
    for(int i=0;i<ui.rows;++i) {
        const auto& r=ui.stock[i];
        if(r.item==item) return i;
        if(r.item!=kEmpty) continue;
        if(r.reserved==item && reserved<0) reserved=i;
        if(r.reserved==kEmpty && empty<0) empty=i;
    }
    return reserved>=0?reserved:empty;
}
void PackRows(CInstance* first,Panel& ui,const std::map<int,int>& bag) {
    Items items(first,ui.kind==Kind::Market);
    const double gain=ui.kind==Kind::Market?Read(ui.host,kCoinGain):-1;
    std::vector<Row> rows;
    for(const auto& [id,count]:bag) {
        if(count<=0) continue;
        Row r;
        r.item=id;
        r.count=r.pack=count;
        r.price=items.Price(id);
        r.coinGain=gain;
        if(ui.kind==Kind::Vault) {
            r.destination=Destination(ui,id);
            if(r.destination>=0) {
                const auto& dest=ui.stock[r.destination];
                r.stored=dest.count;
                r.reserved=dest.reserved;
                r.destinationItem=dest.item;
            }
        }
        r.label=couch_items::Label(first,id);
        rows.push_back(std::move(r));
    }
    ui.rows=int(rows.size());
    if(ui.rows) ui.stock=std::move(rows);
    else ui.stock.assign(1,Row{});
}
void Refresh(CInstance* first,Panel& ui) {
    const int focused=ui.rows?ui.stock[ui.selected].item:kEmpty;
    ui.tick=0;
    ui.rows=0;
    ui.stock.assign(kRows,Row{});
    ui.coins=ui.kind==Kind::Market ? Read(ui.host,kWallet) : -1;
    // Never display a stale snapshot after a failed validation.
    std::map<int,int> bag;
    const bool known=couch_items::Backpack(first,bag);
    ui.loaded=Load(first,ui) && (!ui.pack || known);
    if(!ui.loaded) {
        ui.rows=ui.selected=0;
        ui.stock.assign(1,Row{});
        ui.quantity=1;
        ui.Filter();
        return;
    }
    if(ui.pack) PackRows(first,ui,bag);
    const int n=ui.rows;
    ui.selected=(std::min)(ui.selected,(std::max)(0,n-1));
    // Keep the inspected item in focus when another player sorts or moves
    // the stack. A sold-out item leaves the cursor on the same slot.
    if(focused!=kEmpty && ui.stock[ui.selected].item!=focused) {
        for(int i=0;i<n;++i) if(ui.stock[i].item==focused) {ui.selected=i;break;}
    }
    const auto& choice=ui.stock[ui.selected];
    ui.quantity=choice.item==focused?(std::min)(ui.quantity,Limit(choice)):1;
    if(!ui.pack) for(auto& row:ui.stock) if(row.item!=kEmpty) {
        // Label and DrawIcon bounds-check against the running Data.items table.
        row.label=couch_items::Label(first,row.item);
        if(known) row.pack=bag[row.item];
    }
    if(ui.Filter()) ui.quantity=1;
}
std::string Amount(double n) { return Count(n)?std::to_string(static_cast<long long>(n)):"-"; }
std::string MoneyText(double n) {
    if(!Money(n) || Count(n)) return Amount(n);
    auto str=std::to_string(n);
    while(!str.empty() && str.back()=='0') str.pop_back();
    if(!str.empty() && str.back()=='.') str.pop_back();
    return str;
}
// SellItem creates ceil(rate * quantity) units of item 111. On pickup,
// GainItem adds quantity * PlayerFind().coinGain to .coins. This modifier
// is recomputed by player Step_2 and may change between sale and pickup.
double SaleEstimate(const Row& r,int qty) {
    if(qty<=0 || !(r.price>0) || !(r.coinGain>0)) return -1;
    const double wallet=std::ceil(r.price*qty)*r.coinGain;
    return Money(wallet)?wallet:-1;
}
std::string SaleValue(const Row& r,int qty,bool nl) {
    const double wallet=SaleEstimate(r,qty);
    if(wallet>=0) return MoneyText(wallet)+(nl?" munten verwacht":" coins est.");
    return Amount(std::ceil(r.price*qty))+(nl?" muntdrops":" coin drops");
}
std::string Estimate(const Row& row,int qty,double coins,bool nl) {
    if(qty<1 || qty>row.count || !Count(row.price) || row.price<=0 ||
       static_cast<long long>(row.price)>9007199254740991LL/qty)
        return nl?"prijs onbekend":"price unavailable";
    const double price=row.price*qty;
    std::string line="x"+std::to_string(qty)+"   "+Amount(price)+(nl?" munten":" coins");
    if(!Money(coins)) return line;
    line+="   "+MoneyText(std::abs(coins-price));
    if(coins<price) return line+(nl?" tekort":" short");
    return line+(nl?" over":" left");
}

void BuyEvent(CInstance* first,int item,int qty,double total) {
    // objMarketInventory Step_0 sends the total payment for a bulk buy.
    RValue values[]={String("OnItemBuy"),String("item"),Real(item),String("quantity"),
                     Real(qty),String("value"),Real(total)},out{};
    RValue* args[7];
    for(int i=0;i<7;++i) args[i]=&values[i];
    At<ScriptFn>(kEvent)(first,first,&out,7,args);
    Free(&out);
    for(auto& value:values) Free(&value);
}
// Physical bag cell. Do not call RemoveItem for a sale or a deposit:
// it can debit a different Vault, leaving the selected pack stack intact.
struct BagCell {
    int grid=-1,slot=-1,item=kEmpty;
    double count=0;
};
double GridRead(CInstance* first,int grid,int x,int y) {
    RValue args[]={Real(grid),Real(x),Real(y)},out{};
    const double n=CallBuiltin("ds_grid_get",first,3,args,&out) && IsNumber(out)?ToReal(out):-1;
    Free(&out);
    return n;
}
bool LocateBag(CInstance* first,int host,const Row& row,BagCell& result) {
    const double grid=Read(host,kInventory);
    const int size=Id(Read(host,kBagSize));
    if(!Count(grid) || grid>2147483647 || !size || size>512 ||
       !CallReal(first,"ds_exists",{grid,5}) || CallReal(first,"ds_grid_height",{grid})!=2) return false;
    const double width=CallReal(first,"ds_grid_width",{grid});
    if(!Count(width) || width<size || width>512) return false;
    for(int i=0;i<size;++i) {
        const double id=GridRead(first,int(grid),i,0);
        if(id!=row.item && (id!=kEmpty || result.slot!=-1)) continue;
        const double amount=GridRead(first,int(grid),i,1);
        if(id==row.item) {
            // Ambiguous split stacks or an in-progress native sort.
            if(row.pack<=0 || amount!=row.pack) return false;
            result={int(grid),i,int(id),amount};
            return true;
        }
        if(amount==0 || amount==kEmpty) result={int(grid),i,kEmpty,amount};
    }
    return row.pack==0 && result.slot>=0;
}
// Only numeric cell edits between validation and read-back. No GML script,
// mod event, queued action or controller polling can interleave these writes.
struct Edit {
    enum Field { Bag,Station,Player } field;
    int id,index,column;
    double oldValue,newValue;
    double Get(CInstance* first) const {
        if(field==Bag) return GridRead(first,id,index,column);
        if(field==Player) return Read(id,index);
        return Read(id,kSlots,index*kArray2dStride+column);
    }
    void Set(CInstance* first,double n) const {
        RValue value=Real(n);
        if(field==Bag) {
            RValue args[]={Real(id),Real(index),Real(column),value},out{};
            CallBuiltin("ds_grid_set",first,4,args,&out);
            Free(&out);
        } else if(field==Player) SetVar(id,index,&value);
        else SetVarAt(id,kSlots,index*kArray2dStride+column,&value);
    }
};
enum class Outcome { Done, Changed, Full, Funds, Unavailable, CheckStock };
Outcome Apply(CInstance* first,const std::vector<Edit>& edits) {
    for(const auto& e:edits) if(e.Get(first)!=e.oldValue) return Outcome::Changed;
    for(const auto& e:edits) e.Set(first,e.newValue);
    for(const auto& e:edits) if(e.Get(first)!=e.newValue) {
        for(auto it=edits.rbegin();it!=edits.rend();++it) it->Set(first,it->oldValue);
        for(const auto& prev:edits) if(prev.Get(first)!=prev.oldValue) return Outcome::CheckStock;
        return Outcome::Changed;
    }
    return Outcome::Done;
}
bool ValidCost(const Row& r,int qty) {
    return Count(r.price) && r.price>=1 && qty>0 && r.price<=9007199254740991LL/qty;
}
Outcome Check(const Panel& ui,const Row& r) {
    const int n=ui.quantity;
    if(r.item<0 || r.pack<0 || n<1 || n>r.count || r.count>kMaxCount) return Outcome::Unavailable;
    if(ui.pack) {
        if(ui.kind==Kind::Vault && (r.destination<0 || r.stored>kMaxCount-n)) return Outcome::Full;
        if(ui.kind==Kind::Market && (!(r.price>0) || r.price*n>kMaxCount)) return Outcome::Unavailable;
    } else {
        if(r.pack>kMaxCount-n) return Outcome::Full;
        if(ui.kind==Kind::Market) {
            if(!ValidCost(r,n) || !Money(ui.coins)) return Outcome::Unavailable;
            if(ui.coins<r.price*n) return Outcome::Funds;
        }
    }
    return Outcome::Done;
}
// Final pass runs in the same game-thread tick as Refresh. The native
// purchase and sale scripts are irreversible, so never issue them until
// every reversible debit has been read back. Never retry a callback.
Outcome Commit(CInstance* first,const Panel& ui,int owner) {
    const auto r=ui.stock[ui.selected];
    const auto status=Check(ui,r);
    if(status!=Outcome::Done) return status;
    const int n=ui.quantity,host=ui.host;
    const bool pack=ui.pack,market=ui.kind==Kind::Market;
    const double value=Items(first,market && pack).Price(r.item);
    if(value<0 || (market && pack && (value!=r.price || Read(host,kCoinGain)!=r.coinGain)) ||
       couch_items::NativeUI(first) ||
       Identify(FindInstance(ui.id))!=ui.kind) return Outcome::Unavailable;
    std::vector<Edit> edits;
    std::map<int,int> before;
    BagCell cell;
    if(market && !pack) {
        if(!(Script(first,kHasSpace,r.item)>.5)) return Outcome::Full;
        const double total=r.price*n,remaining=ui.coins-total;
        if(!Money(remaining) || remaining+total!=ui.coins) return Outcome::Unavailable;
        edits.push_back({Edit::Player,host,kWallet,0,ui.coins,remaining});
        // The next objMarket Step clears the item on a sold-out row.
        edits.push_back({Edit::Station,ui.id,ui.selected,1,r.count,r.count-n});
    } else {
        if(!LocateBag(first,host,r,cell)) return Outcome::Full;
        if(pack && (!couch_items::Backpack(first,before) || before[r.item]!=r.pack)) return Outcome::Changed;
        const int next=r.pack+(pack?-n:n);
        edits.push_back({Edit::Bag,cell.grid,cell.slot,1,cell.count,double(next)});
        if(!next || !r.pack)
            edits.push_back({Edit::Bag,cell.grid,cell.slot,0,double(cell.item),double(next?r.item:kEmpty)});
        // Both native inventory handlers return the host to tool slot 0
        // when a selected stack is emptied. Leave all other belts alone.
        if(!next && Script(first,kToolSelected)==r.item) {
            const double selected=Read(host,kSelectedTool);
            if(!Count(selected)) return Outcome::Unavailable;
            if(selected!=0) edits.push_back({Edit::Player,host,kSelectedTool,0,selected,0});
        }
        if(!market) {
            const int slot=pack?r.destination:ui.selected;
            const double was=pack?r.stored:r.count,now=was+(pack?n:-n);
            edits.push_back({Edit::Station,ui.id,slot,1,was,now});
            if(!now || !was) edits.push_back({Edit::Station,ui.id,slot,0,
                double(pack?r.destinationItem:r.item),double(now?r.item:kEmpty)});
        }
    }
    if(!Host(first,host) || !Same(FindInstance(ui.id),ui)) return Outcome::Changed;
    // The price, assignment or item ID may have changed without a change
    // in the numeric quantity. Revalidate each before applying a blind delta.
    if(cell.slot>=0 && (Read(host,kInventory)!=cell.grid || Read(host,kBagSize)<=cell.slot ||
       GridRead(first,cell.grid,cell.slot,0)!=cell.item)) return Outcome::Changed;
    if(!market || !pack) {
        const int index=pack?r.destination:ui.selected;
        const int base=index*kArray2dStride;
        if(Read(ui.id,kCapacity)<=index ||
           Read(ui.id,kSlots,base)!=(pack?r.destinationItem:r.item) ||
           Read(ui.id,kSlots,base+2)!=(market?r.price:r.reserved)) return Outcome::Changed;
    }
    const auto applied=Apply(first,edits);
    if(applied!=Outcome::Done) return applied;
    if(market && !pack) {
        // GainItem routes to auto-storage, gear and the toolbar as usual.
        Script(first,kGain,r.item,n);
        if(Host(first,host)) BuyEvent(first,r.item,n,r.price*n);
    } else {
        if(pack && owner==2) couch_items::ReconcileSpend(first,before);
        if(pack) couch_items::ValidateShares(first);
        // SellItem applies live buffs, skill multipliers, XP, OnItemSell
        // and a real coin drop at the host. Do not credit the wallet too.
        if(market) Script(first,kSell,r.item,n);
        if(Host(first,host)) Script(first,kPinned);
        if(Host(first,host)) Script(first,kToolbarRefresh);
    }
    return Host(first,host) && Same(FindInstance(ui.id),ui)?Outcome::Done:Outcome::CheckStock;
}
void Result(Panel& ui,Outcome status,int qty=0) {
    const bool nl=home::Config().dutch!=0;
    const bool market=ui.kind==Kind::Market;
    switch(status) {
    case Outcome::Done:
        ui.feedback=ui.pack?(market?(nl?"verkocht":"sold"):(nl?"opgeslagen":"stored")):
                           (market?(nl?"gekocht":"bought"):(nl?"gepakt":"taken"));
        ui.feedback+=" x"+std::to_string(qty);
        break;
    case Outcome::Changed: ui.feedback=nl?"gewijzigd   controleer":"stock changed   check again";break;
    case Outcome::Full: ui.feedback=nl?"geen ruimte":"no room for this stack";break;
    case Outcome::Funds: ui.feedback=nl?"te weinig munten":"not enough coins";break;
    case Outcome::CheckStock: ui.feedback=nl?"controleer voorraad":"check stock before retry";break;
    default: ui.feedback=nl?"niet beschikbaar":"unavailable";break;
    }
    ui.notice=90;
}
bool SameQuote(const Row& a,const Row& b) {
    return a.item==b.item && a.count==b.count && a.pack==b.pack && a.price==b.price &&
        a.destination==b.destination && a.stored==b.stored && a.reserved==b.reserved &&
        a.destinationItem==b.destinationItem && a.coinGain==b.coinGain;
}
void CancelOrder(Panel& ui,int owner) {
    if(ui.kind==Kind::Market && ui.order.meter) home::CancelDecision(owner);
    ui.order={};
}
bool Warn(Panel& ui,int owner,int meter) {
    if(!meter) return false;
    if(ui.kind!=Kind::Market) return true;
    const auto& order=ui.order;
    const auto value=ui.pack?SaleValue(order.row,order.qty,false):Amount(order.row.price*order.qty)+" coins";
    const auto action=std::string(ui.pack?"sell x":"buy x")+std::to_string(order.qty)+" "+order.row.label+" "+value;
    return home::Decision(owner,action,meter,60,order.meter);
}
} // namespace

bool Supports(CInstance* target) { return Identify(target)!=Kind::None; }
bool Active(int owner) { return (owner==1 || owner==2) && panels[owner-1].id>0; }
void Close(int owner) {
    if(!Active(owner)) return;
    auto& ui=panels[owner-1];
    CancelOrder(ui,owner);
    ui={};
}
void Reset() {
    Close(1);
    Close(2);
    marks[0]=marks[1]={};
}

bool Inspect(CInstance* first,CInstance* target,int owner) {
    if((owner!=1 && owner!=2) || !first || !target) return false;
    Panel ui;
    ui.tabs.tilted=true; // release the aim stick before filtering
    ui.host=Instance(first);
    ui.kind=Identify(target);
    if(!Host(first,ui.host) || ui.kind==Kind::None) return false;
    ui.id=Instance(target);
    ui.object=Id(GetBuiltinReal(target,va::YYVar_object_index));
    ui.x=GetBuiltinReal(target,va::YYVar_x);
    ui.y=GetBuiltinReal(target,va::YYVar_y);
    if(!ui.id || FindInstance(ui.id)!=target || !std::isfinite(ui.x) || !std::isfinite(ui.y) ||
       !Near(owner==1?first:puppet::Instance(couch::GuestPeer()),ui)) return false;
    Refresh(first,ui);
    panels[owner-1]=ui;
    return true;
}

int Bookmark(int owner) {
    if(!Active(owner)) return -1;
    const auto& ui=panels[owner-1];
    marks[owner-1]={ui,ui.selected,ui.stock[ui.selected].item,ui.tabs,ui.pack};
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
    if(mark.pack) {ui.pack=true;Refresh(first,ui);}
    ui.tabs=mark.tabs;ui.tabs.tilted=true;
    if(mark.row<ui.rows && ui.stock[mark.row].item==mark.item) ui.selected=mark.row;
    else if(mark.item!=kEmpty) for(int i=0;i<ui.rows;++i) {
        if(ui.stock[i].item==mark.item) {ui.selected=i;break;}
    }
    ui.Filter();
    return true;
}

bool Step(CInstance* first,CInstance* second,const couch_input::Pad& pad,int owner) {
    static bool committing=false;
    if(committing || !Active(owner)) return false;
    auto& ui=panels[owner-1];
    CInstance* target=FindInstance(ui.id);
    if(!pad.connected || !Host(first,ui.host) ||
       !Same(target,ui) || !Near(owner==1?first:second,ui) || couch_input::SharedMenu()) {
        Close(owner);
        return false;
    }
    constexpr unsigned a=XINPUT_GAMEPAD_A,b=XINPUT_GAMEPAD_B,x=XINPUT_GAMEPAD_X;
    // A native reward, dialogue or transition can cover this panel while
    // NativeUI is still false. A hidden panel may never transact.
    const bool shown=!home::requireDecisionDraw ||
        (ui.presented && GetTickCount64()-ui.presented<=250);
    ui.presented=0;
    if(home::nativeOverlayHidden) {CancelOrder(ui,owner);return false;}
    if(ui.notice>0) --ui.notice;
    // PanelButtons emits this edge only after a fresh, uninterrupted Y
    // hold. Search results are display-only. The sole event target is
    // always the original nearby station, checked for identity and reach.
    if(!ui.order.meter && pad.pressed==XINPUT_GAMEPAD_Y && pad.down==XINPUT_GAMEPAD_Y &&
       party::Owner(owner)<=2) {
        const bool open=Identify(target)==ui.kind && !couch_items::NativeUI(first);
        Close(owner);
        if(!open) return false;
        PerformEvent(target,first,kEvOther,kEvUser0+1);
        return true;
    }
    if(ui.search.item!=kEmpty) {
        if((pad.pressed&b) || pad.pressed==x) {
            ui.search={};ui.tabs.tilted=true;
            Refresh(first,ui);
            return false;
        }
        const int page=int(bool(pad.pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER))-
                       int(bool(pad.pressed&XINPUT_GAMEPAD_LEFT_SHOULDER));
        if(++ui.tick>=90 || page || pad.pressed==XINPUT_GAMEPAD_A) Locate(first,ui);
        const int pages=ui.search.Pages();
        ui.search.page=(ui.search.page+page+pages)%pages;
        return false;
    }
    if(pad.pressed&b) {Close(owner);return false;}
    auto& order=ui.order;
    if(order.meter) {
        if(pad.down!=a || (pad.pressed&~a) || pad.slot!=order.device || order.epoch!=couch_input::FocusEpoch() ||
           order.seat!=party::Owner(owner) || order.generation!=party::roster[order.seat].generation ||
           std::abs(pad.y)>.55f || std::abs(pad.rx)>.68f ||
           !shown || couch_items::NativeUI(first)) {
            CancelOrder(ui,owner);
            return false;
        }
        const int next=order.hold.Step(order.meter);
        const bool done=next>=60;
        if(++ui.tick>=15 || done) {
            Refresh(first,ui);
            if(ui.tabs.Empty() || order.index!=ui.selected || order.qty!=ui.quantity ||
               !SameQuote(order.row,ui.stock[ui.selected])) {
                CancelOrder(ui,owner);
                Result(ui,Outcome::Changed);
                return false;
            }
        }
        if(!Warn(ui,owner,next)) {CancelOrder(ui,owner);return false;}
        order.meter=next;
        if(done) {
            const int qty=order.qty,id=ui.id,host=ui.host,item=order.row.item,seat=order.seat;
            const char* action=ui.kind==Kind::Market?(ui.pack?"sell":"buy"):(ui.pack?"store":"take");
            order={};
            committing=true;
            const auto outcome=Commit(first,ui,owner);
            committing=false;
            Log("couch: P%d trade %s station=%d item=%d qty=%d result=%d",seat,action,id,item,qty,int(outcome));
            // A native script may have changed rooms or closed the panel.
            if(ui.id!=id || !Host(first,host) || !Same(FindInstance(id),ui)) {
                Close(owner);
                return false;
            }
            Result(ui,outcome,qty);
            ui.quantity=1;
            Refresh(first,ui);
        }
        return false;
    }
    if(pad.pressed==XINPUT_GAMEPAD_LEFT_SHOULDER || pad.pressed==XINPUT_GAMEPAD_RIGHT_SHOULDER) {
        ui.pack=!ui.pack;
        ui.tabs={};ui.tabs.tilted=true;
        ui.rows=ui.selected=ui.notice=0;ui.quantity=1;
        Refresh(first,ui);
        return false;
    }
    const int prior=ui.tabs.Empty()?kEmpty:ui.stock[ui.selected].item;
    if(ui.tabs.Flick(pad.rx,prior)){
        ui.notice=0;
        Refresh(first,ui);
        ui.tabs.Restore(ui.stock,ui.selected,[](const Row& row){return row.item;});
        ui.Filter();
        ui.quantity=1;
        return false;
    }
    const int axis=pad.y>.55f?1:pad.y<-.55f?-1:0;
    int delta=int(bool(pad.pressed&XINPUT_GAMEPAD_DPAD_DOWN))-int(bool(pad.pressed&XINPUT_GAMEPAD_DPAD_UP));
    if(!delta && axis!=ui.axis) delta=axis;
    ui.axis=axis;
    const int adjust=int(pad.pressed==XINPUT_GAMEPAD_DPAD_RIGHT)-int(pad.pressed==XINPUT_GAMEPAD_DPAD_LEFT);
    const int page=ui.pack?int(pad.pressed==couch_input::kRT)-int(pad.pressed==couch_input::kLT):0;
    const bool start=pad.pressed==a && pad.down==a && pad.slot>=0 && pad.slot<4;
    const auto old=start?ui.stock[ui.selected]:Row{};
    const int index=ui.selected,qty=ui.quantity;
    if(++ui.tick>=15 || delta || page || adjust || pad.pressed==x || pad.pressed==a) Refresh(first,ui);
    if(ui.tabs.Empty()) return false;
    if(delta || page) {
        ui.notice=0;
        if(page) ui.tabs.position=std::clamp(ui.tabs.position+page*kRows,0,ui.tabs.Size()-1);
        else ui.tabs.position=(ui.tabs.position+ui.tabs.Size()+delta)%ui.tabs.Size();
        ui.selected=ui.tabs.rows[ui.tabs.position];
        ui.quantity=1;
        return false;
    }
    const auto& row=ui.stock[ui.selected];
    if(row.item==kEmpty || row.item!=prior) return false;
    if(adjust || pad.pressed==x || start) ui.notice=0;
    if(adjust) ui.quantity=adjust<0 && ui.quantity==1 && !ui.pack && ui.kind==Kind::Vault ?
        Limit(row):std::clamp(ui.quantity+adjust,1,Limit(row));
    if(start) {
        if(index!=ui.selected || qty!=ui.quantity || !SameQuote(old,row)) {
            Result(ui,Outcome::Changed);
            return false;
        }
        const auto status=Check(ui,row);
        if(status!=Outcome::Done) {Result(ui,status);return false;}
        if(!shown || std::abs(pad.y)>.55f || std::abs(pad.rx)>.68f || couch_items::NativeUI(first)) return false;
        order.row=row;
        order.device=pad.slot;
        order.index=ui.selected;
        order.qty=ui.quantity;
        order.seat=party::Owner(owner);
        order.generation=party::roster[order.seat].generation;
        order.epoch=couch_input::FocusEpoch();
        const int next=order.hold.Step(0);
        if(Warn(ui,owner,next)) order.meter=next;
        else order={};
    } else if(pad.pressed==x && (ui.pack || ui.kind==Kind::Market)) {
        ui.quantity=ui.quantity>1?1:ui.pack?Limit(row):Affordable(row,ui.coins);
    } else if(pad.pressed==x) {
        ui.search.item=row.item;
        ui.search.label=row.label;
        Locate(first,ui);
    }
    return false;
}

void Draw(CInstance* world,bool bottom,int owner) {
    if(!world || !Active(owner)) return;
    auto& ui=panels[owner-1];
    const bool market=ui.kind==Kind::Market;
    const auto& config=home::Config();
    const bool nl=config.dutch!=0;
    const double w=gui::GuiWidth(),h=gui::GuiHeight();
    const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
    const double x=owner==1 ? (bottom && w>1.55*h ? .109*w : 24*s) : w-456*s;
    const int offsetRows=(ui.tabs.position/kRows)*kRows;
    const int visible=(std::min)(kRows,ui.tabs.Size()-offsetRows);
    const int pitch=visible<=6?31:23;
    const int compact=ui.search.item!=kEmpty?0:!visible?118:(std::max)(0,200-visible*pitch);
    const double y=h*(bottom ? (owner==1 ? .25 : .75) : .5)-207*s;
    const int accent=home::Color(party::ColorIndex(party::Owner(owner),config.color1,config.color2));
    const int gold=gui::Rgb(255,230,151),white=gui::kWhite;
    auto text=[&](double dx,double dy,const std::string& str,double scale,int colour,double width,bool right=false) {
        if(dy>=318) dy-=compact;
        const double fit=(std::min)(scale,width/(18.*(std::max)(size_t(1),str.size())));
        gui::Text(x+dx*s,y+dy*s,str,fit*s,colour,right?gui::kAlignRight:gui::kAlignLeft);
    };
    gui::PersonalPanel({x,y,x+432*s,y+(414-compact)*s},s);
    const auto mode=market?(ui.pack?(nl?"verkoop":"sell"):(nl?"koop":"buy")):
        (ui.pack?(nl?"opslag":"store"):(nl?"kluis":"vault"));
    const auto title=("p"+std::to_string(party::Owner(owner))+" ")+mode;
    text(18,30,title,1.03,accent,182);
    if(market) text(414,30,(nl?"munten ":"coins ")+MoneyText(ui.coins),.83,gold,205,true);
    if(ui.search.item!=kEmpty) {
        const auto& q=ui.search;
        const int offset=q.page*kPerPage;
        text(414,30,std::to_string(q.page+1)+"/"+std::to_string(q.Pages()),.75,white,130,true);
        couch_items::DrawIcon(world,q.item,x+32*s,y+70*s,28*s);
        text(56,70,q.label,.93,white,354);
        if(q.total<0) text(18,168,nl?"zoeken mislukt":"scan unavailable",.90,white,392);
        else {
            text(18,108,nl?"actieve kluizen":"active vaults",.83,gold,218);
            text(414,108,Amount(q.total),.83,gold,160,true);
            for(int i=offset;i<(std::min)(int(q.hits.size()),offset+kPerPage);++i) {
                const auto& hit=q.hits[i];
                const auto name=(nl?"eiland ":"island ")+hit.island+
                    (hit.here?(nl?"   hier":"   here"):"");
                const double cy=144.+(i-offset)*30.;
                text(20,cy,name,.78,hit.here?accent:white,222);
                text(414,cy,Amount(hit.count),.78,white,160,true);
            }
            if(q.hits.empty()) text(18,178,nl?"geen voorraad":"none in active vaults",.8,white,390);
        }
        text(18,327,nl?"alleen actieve kluizen":"active vaults only",.76,gold,395);
        text(18,356,nl?"lb rb pagina   a vernieuw":"lb rb pages   a refresh",.72,white,395);
        text(18,384,party::Owner(owner)<=2?
             (nl?"b terug  houd y  deze kluis":"b back   hold y  local vault"):
             (nl?"b terug naar kluis":"b back to nearby vault"),.74,white,395);
        return;
    }
    if(ui.pack) ui.tabs.Draw(x,y,s,accent,nl,market?(nl?"verkoop":"can sell"):(nl?"ruimte":"space"),
        market?(nl?"geen":"locked"):(nl?"vol":"full"));
    else ui.tabs.Draw(x,y,s,accent,nl,market?(nl?"koop":"can buy"):(nl?"in tas":"in pack"),
        market?(nl?"tekort":"short"):(nl?"mist":"absent"));
    if(visible) {
        const auto page=std::to_string(offsetRows/kRows+1)+"/"+std::to_string((ui.tabs.Size()+kRows-1)/kRows);
        text(20,89,ui.tabs.Size()>kRows?"lt rt  "+page:nl?"voorwerp":"item",.67,gold,201);
        text(296,89,nl?"aantal":"qty",.67,gold,68,true);
        text(412,89,market?(ui.pack?(nl?"per 1":"for 1"):(nl?"prijs":"each")):
             (ui.pack?(nl?"kluis":"vault"):(nl?"tas":"pack")),.67,gold,107,true);
        for(int row=0;row<visible;++row) {
            const int i=ui.tabs.rows[offsetRows+row];
            const double cy=112.+pitch*row;
            const auto& r=ui.stock[i];
            if(i==ui.selected) gui::Fill({x+12*s,y+(cy-12)*s,x+420*s,y+(cy+12)*s},accent,.23);
            if(r.item==kEmpty) {
                text(46,cy,nl?"leeg":"empty",.65,white,170);
                continue;
            }
            couch_items::DrawIcon(world,r.item,x+29*s,y+cy*s,21*s);
            text(46,cy,r.label,.73,white,176);
            text(296,cy,Amount(r.count),.73,white,68,true);
            text(412,cy,market?MoneyText(ui.pack?SaleEstimate(r,1):r.price):ui.pack?(r.destination<0?"-":Amount(r.stored)):Amount(r.pack),
                 .73,market?gold:white,108,true);
        }
        const auto& selected=ui.stock[ui.selected];
        if(selected.item!=kEmpty) {
            text(18,318,selected.label,.76,accent,235);
            text(414,318,(nl?"teamtas ":"team pack ")+Amount(selected.pack),.72,white,154,true);
            const auto quantity="x"+std::to_string(ui.quantity);
            if(market && !ui.pack) text(18,340,Estimate(selected,ui.quantity,ui.coins,nl),.69,gold,395);
            else if(market) {
                const auto sale=selected.price>0?quantity+"   "+SaleValue(selected,ui.quantity,nl):
                    (nl?"niet te koop":"cannot sell");
                text(18,340,sale,.72,gold,395);
            } else {
                const auto action=ui.pack?(selected.destination<0?(nl?"kluis vol":"vault full"):(nl?"opslaan ":"store ")):
                    (nl?"pakken ":"take ");
                text(18,340,std::string(action)+(ui.pack && selected.destination<0?"":quantity),.72,gold,215);
                if(const auto value=couch_items::ValueLabel(world,selected.item); !value.empty())
                    text(414,340,value,.69,gold,154,true);
            }
        }
    } else {
        const bool unknown=!ui.loaded || (market && !Money(ui.coins)) ||
            std::any_of(ui.stock.begin(),ui.stock.end(),[&](const Row& row){
                return row.item!=kEmpty && (market?row.price<=0:row.pack<0);
            });
        text(18,135,unknown?(nl?"voorraad onbekend":"stock unavailable"):
             ui.pack && !ui.rows?(nl?"teamtas leeg":"team pack empty"):
             (nl?"geen resultaten":"no matches   rs to switch"),.80,white,395);
    }
    const bool item=visible && ui.stock[ui.selected].item!=kEmpty;
    if(item && !home::nativeOverlayHidden && s>0) ui.presented=GetTickCount64();
    const auto action=market?(ui.pack?(nl?"verkoop":"sell"):(nl?"koop":"buy")):
        (ui.pack?(nl?"opslaan":"store"):(nl?"pak":"take"));
    if(ui.order.meter) {
        const auto line=std::string(nl?"houd a   ":"hold a   ")+action+" x"+std::to_string(ui.order.qty);
        text(18,362,line,.77,accent,395);
        gui::Fill({x+18*s,y+(380-compact)*s,x+414*s,y+(389-compact)*s},gui::Rgb(31,49,73),1.);
        gui::Fill({x+18*s,y+(380-compact)*s,x+(18+396*ui.order.meter/60.)*s,y+(389-compact)*s},accent,1.);
    } else {
        const auto alternate=market?(ui.pack?(nl?"koop":"buy"):(nl?"verkoop":"sell")):
            (ui.pack?(nl?"pak":"take"):(nl?"opslag":"store"));
        if(ui.notice>0) text(18,362,ui.feedback,.75,gold,395);
        else if(item) {
            const auto quick=(!market && !ui.pack)?(nl?"zoek":"find"):(ui.quantity>1?"1":"max");
            auto hint=std::string(nl?"l/r aantal  x ":"l/r qty  x ")+quick+(nl?"  houd a ":"  hold a ")+action;
            text(18,362,hint,.71,white,395);
        } else text(18,362,nl?"omhoog/omlaag   a vernieuw":"up/down   a refresh",.72,white,395);
        const auto full=party::Owner(owner)>2?"":(nl?"   houd y pauze":"   hold y pauses");
        text(18,384,std::string("lb/rb ")+alternate+full+(nl?"   b terug":"   b back"),.69,white,395);
    }
}
}
