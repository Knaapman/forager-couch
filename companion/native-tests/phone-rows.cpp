// Execute production panel readouts against distinct, simulated panel state.
// Link only the offline readers. Never invoke game scripts or load game assets.
#undef COUCH_FOUR
#define main original_fixture
#include "couch_trade_test/test.cpp"
#undef main
#include "couch_land.cpp"
namespace yyc {
uintptr_t g_imageDelta=0;
RValue* GlobalVar(int) {CHECK(false);return nullptr;}
}
namespace coop::home {void Notify(const std::string&,int){CHECK(false);} }
namespace land=coop::couch_land;
namespace trade=coop::couch_trade;
namespace party=coop::party;
using coop::companion::Journal;
static Journal capture() {
    const auto active=party::Seat();
    Journal journal;
    land::PhoneRows(journal);
    trade::PhoneRows(journal);
    CHECK(party::Seat()==active);
    return journal;
}
static void seed(int seat) {
    party::Scope scope(seat);
    const int bank=party::Lane(seat)-1;
    auto& l=land::panels[bank];
    l={};l.open=true;l.owned[seat*7]=true;
    auto& t=trade::panels[bank];
    t={};
    t.id=300+seat;t.rows=4;t.loaded=true;
    t.kind=seat%2?trade::Kind::Vault:trade::Kind::Market;
    t.pack=seat>2;
    t.tabs.rows={-1,1,2,3,7,100};
    t.stock[0].item=666;t.stock[0].label="filtered";
    t.stock[2].item=777;t.stock[2].label="";
    auto& r=t.stock[1];
    r.item=100+seat;r.label="seat "+std::to_string(seat);r.count=10+seat;
    r.price=4.5;r.coinGain=2;r.pack=9;r.stored=17;
}
int main() {
    party::Clear();
    for(int s=1;s<=4;++s){party::Bind(s,s-1);seed(s);}
    land::prices[8]={91,1};
    for(int current:{2,3,4}) {
        party::Scope scope(current);
        auto out=capture();
        CHECK(out.vault.size()==2 && out.market.size()==2 && out.lands.size()==4*49);
        for(int s=1;s<=4;++s) {
            const auto& row=(s%2?out.vault:out.market)[(s-1)/2];
            CHECK(row.seat==s && row.name=="seat "+std::to_string(s) && row.item==100+s);
            CHECK(row.badge==std::to_string(10+s));
            const char* text[]={"","backpack 9","buy 4.5 C","stored 17","sell estimate 10 C"};
            CHECK(row.description.find(text[s])!=std::string::npos);
            for(int t=0;t<49;++t){
                const auto& tile=out.lands[(s-1)*49+t];
                CHECK(tile.seat==s && (tile.description=="owned")==bool(t==s*7));
                CHECK((tile.description.find("last price 91 C")!=std::string::npos)==bool(s==1 && t==8));
            }
        }
    }
    puts("PASS vault, market, stored and sell views and 49 land tiles per reader stay isolated under every active guest bank");
    party::Leave(3);
    auto remaining=capture();
    CHECK(remaining.lands.size()==147 && remaining.vault.size()==1 && remaining.market.size()==2);
    for(const auto& row:remaining.lands) CHECK(row.seat!=3);
    // Close the actual panels before reusing a slot, as CloseBag does on leave.
    for(int s=1;s<=4;++s){
        party::Scope scope(s);
        const int lane=party::Lane(s);
        land::Close(lane);
        trade::Close(lane);
    }
    party::Bind(3,3);
    auto closed=capture();
    CHECK(closed.lands.empty() && closed.vault.empty() && closed.market.empty());
    seed(3);
    party::Scope scope(3);
    auto& t=trade::panels[1];
    auto& r=t.stock[1];
    r.item=56;r.label="new stock";r.count=3;
    const auto changed=capture();
    CHECK(changed.lands.size()==49 && changed.market.empty() && changed.vault.size()==1);
    CHECK(changed.vault[0].seat==3 && changed.vault[0].item==56 && changed.vault[0].badge=="3");
    t.rows=0;t.loaded=false;
    CHECK(capture().vault.empty());
    puts("PASS closed, left, rejoined, refreshed, empty and filtered panels never return stale seat rows");
}
