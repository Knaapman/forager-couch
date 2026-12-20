#pragma once

#include "yyc.h"
#include <map>
namespace couch_input { struct Pad; }

namespace coop::couch { bool GuestCueAllowed(yyc::CInstance* actor); }
namespace coop::couch_items {
void SyncGear(yyc::CInstance* first,yyc::CInstance* second);
// Deduplicate only a real interaction with the same pet in this step.
inline int petAction=0;
inline void BeginInteractionFrame() {petAction=0;}
inline bool ClaimPet(int id) {
    if(id<=0 || id==petAction) return false;
    petAction=id;
    return true;
}
// Tick outside BeginActing. True means the second pad should not also move its puppet.
bool Tick(yyc::CInstance* p1, yyc::CInstance* p2, const couch_input::Pad& pad);
void Draw(yyc::CInstance* p2);
void Reset(bool keepGoals=false);
void ClosePersonal();
void HostStep(yyc::CInstance* first);
bool HostStation(yyc::CInstance* station); // native P1 interaction, never the explicit full menu
yyc::CInstance* SharedCollector(yyc::CInstance* other);
void Pickup(yyc::CInstance* drop, yyc::CInstance* owner, yyc::EventFn collect);
void Harvest(double x, double y);
bool NativeUI(yyc::CInstance* first);
bool FullScreenMenu(yyc::CInstance* first);
bool BagOpen(int owner=2);
struct PackMark {
    int item=-1,filter=0,help=0,tool=-1,request=-1;
    bool tools=false,requests=false,supplies=false;
    int supply=-1;
    int skill=-1;
    bool quickSkills=false;
};
PackMark BookmarkBag(int owner);
bool ResumeBag(yyc::CInstance* first,int owner,const PackMark& mark);
void SideStep(yyc::CInstance* first,const couch_input::Pad& pad,int owner);
bool SideOpen(int owner);
void DrawSide(yyc::CInstance* first,double scale,int owner);
std::string Confirmation();
int TravelProgress();
void CancelOffer();
void CloseBag(int owner=2);
void DrawBag(yyc::CInstance* world,bool bottom=false,int owner=2);
std::string Prompt();
bool BorrowedMenu();
bool Backpack(yyc::CInstance* first,std::map<int,int>& counts);
void ReconcileSpend(yyc::CInstance* first,const std::map<int,int>& before);
const char* Meal(yyc::CInstance* first);
const char* HostMeal(yyc::CInstance* first,int chosen=-1);
std::string HostVitals(yyc::CInstance* first);
bool Eat(yyc::CInstance* first);
struct MealEffect {
    double hearts=0,energy=0;
    int xp=0;
    bool mineral=false;
    bool rare=false;
    bool ConfirmTwice() const { return mineral || rare; }
};
inline bool BossSigil(int item) {
    // The four sigils handled by the installed version's native UseSigil.
    return item==237 || item==238 || item==240 || item==317;
}
bool Food(yyc::CInstance* first,int item,MealEffect* effect=nullptr);
bool TryFairy(yyc::CInstance* first);
const char* SupplyAction(yyc::CInstance* first,int owner,int item,int total,int second,unsigned action);
bool ConsumeArrow(yyc::CInstance* first);
std::string Label(yyc::CInstance* first, int item);
void DrawIcon(yyc::CInstance* world,int item,double x,double y,double size);
bool BagStep(yyc::CInstance* first, const couch_input::Pad& pad, unsigned frames,int owner=2);
}  // namespace coop::couch_items
