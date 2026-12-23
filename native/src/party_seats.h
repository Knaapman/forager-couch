#pragma once
#include <array>
#include <cstdint>
#include <tuple>
#include <utility>

// A participant keeps their number when a device, pane or connection changes.
// Only the game thread changes this table. Device polling on other threads
// must not dereference it.
namespace coop::party {
constexpr int capacity=4;
constexpr bool Valid(int seat) {return seat>=1 && seat<=capacity;}
constexpr unsigned Bit(int seat) {return Valid(seat)?1u<<(seat-1):0u;}
// A panel stays on its assigned side until the divider is gone. The
// actor can already be visible through the adjoining camera during a fold.
struct Pane { int view=0; double x=0,y=0,w=1,h=1; int cue=0; };
struct Participant {
    bool present=false;
    int connection=0, device=-1;
    unsigned generation=0;
    Pane pane{};
};
inline std::array<Participant,capacity+1> roster{};
inline unsigned revision=1;
inline thread_local int current=2;
inline int Seat(){return current;}
inline int Index(){return Seat()-2;}
inline int Owner(int lane){return lane==2?Seat():lane;}
inline int Lane(int seat){return seat>1?2:seat;}
// Existing panel code has one host lane and one guest lane. Keep host and
// world objects stationary, selecting the matching guest's working set
// when dispatching that guest. Nested native callbacks restore the caller.
struct Selection {
    inline static Selection* head=nullptr;
    Selection* next=head;
    Selection(){head=this;}
    virtual void swapWith(int i)=0;
};
template<class... Values>
struct GuestBank final : Selection {
    std::tuple<Values&...> live;
    std::array<std::tuple<Values...>,2> stored;
    explicit GuestBank(Values&... refs):live(refs...),stored{{live,live}}{}
    template<std::size_t... I> void swapAt(int i,std::index_sequence<I...>){
        using std::swap;
        (swap(std::get<I>(live),std::get<I>(stored[i])),...);
    }
    void swapWith(int i) override {swapAt(i,std::index_sequence_for<Values...>{});}
};
inline void Select(int seat){
    if(current==seat) return;
    for(auto b=Selection::head;b;b=b->next){
        if(current>2) b->swapWith(current-3);
        if(seat>2) b->swapWith(seat-3);
    }
    current=seat;
}
struct Scope {
    int prior=current;
    explicit Scope(int guest) { Select(guest>=2 && Valid(guest)?guest:2); }
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    ~Scope(){Select(prior);}
};
template<class F> inline void As(int seat,F fn){Scope select(seat);fn();}
inline bool Joined(int seat){return Valid(seat) && (seat==1 || roster[seat].present);}
inline int Count(){return 1+int(Joined(2))+int(Joined(3))+int(Joined(4));}
inline bool Extended(){return Joined(3)||Joined(4);}
inline unsigned Mask(){return 1|(Joined(2)?2:0)|(Joined(3)?4:0)|(Joined(4)?8:0);}
inline void Bind(int seat,int device,int connection=0){
    if(!Valid(seat)) return;
    auto& p=roster[seat];
    if(p.present && p.device==device && p.connection==connection) return;
    p={true,connection,device,++revision,{}};
}
inline void Leave(int seat){
    if(!Valid(seat) || !roster[seat].present) return;
    roster[seat]={}; ++revision;
}
inline void Clear(){roster={};++revision;}
inline void SetPane(int seat,int view,double x,double y,double w,double h,int cue=0){
    if(Valid(seat)) roster[seat].pane={view,x,y,w,h,cue};
}
inline int CueView(int seat){
    if(!Valid(seat)) return 0;
    const auto& pane=roster[seat].pane;
    return pane.cue?pane.cue:pane.view;
}
inline bool Contains(int view,int seat){
    return Joined(seat) && (view==0 || !roster[seat].pane.view || roster[seat].pane.view==view);
}
// The first six swatches are saved P1/P2 preferences. Extra players
// keep their own accent even if another player leaves or changes colour.
inline constexpr int ColorIndex(int seat,int first,int second) {
    if(seat==1) return first;
    if(seat==2) return second;
    return seat==3?6:seat==4?7:0;
}
}
