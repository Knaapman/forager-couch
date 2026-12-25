#pragma once

#include "yyc.h"
#include <map>
#include <vector>
namespace couch_input { struct Pad; }

namespace coop::couch {
bool GuestCueAllowed(yyc::CInstance* actor);
bool HostCueHidden();
// Steam 4.1.9 action prompts. Match only world Draw_0 calls that
// resolve the controller sheet immediately before draw_sprite_ext.
// Several stations implement their own copy instead of parObject.
// Never filter the generic UI, text, tool or save-slot sprite calls.
inline bool HostActionSprite(uintptr_t caller) {
    switch(caller) {
    case 0x00990069: case 0x00B11ABB: case 0x00B427B2: // entity, fairy, boss key
    case 0x00B73003: case 0x00BCD715: case 0x00BE4226: // object, vault, ballista
    case 0x00BECA14: case 0x00BF6E2D: case 0x00C014AE: // mill, flower press, bank
    case 0x00C14EB2: case 0x00C2C980: case 0x00C36B54: // shrine, display, Void
    case 0x00C40CB8: case 0x00C4B708: case 0x00C56658: case 0x00C601F8: // chests
    case 0x00C68A56: case 0x00C9C3D4: case 0x00C9F2BF: // obelisk, tree, wardrobe
    case 0x00CB161B: case 0x00CB856D: case 0x00CC6BB5: // museum, bundle, statue
    case 0x00CD50F4: case 0x00CEA8B3: case 0x00CF4DC1: // terminal, wizard, pillar
    case 0x00D0060B: case 0x00D148EB: case 0x00D1975B: case 0x00D2CD7B: // dungeons
    case 0x00D27C12: case 0x00D41661: case 0x00D45F86: case 0x00FE71DB: // cart, portals, exit
        return true;
    default: return false;
    }
}
}
namespace coop::couch_items {
void SyncGear(yyc::CInstance* first,yyc::CInstance* second);
// Deduplicate only a real interaction with the same pet in this step.
inline int petAction=0;
// parObject.Step can dispatch before objPlayer.Step has polled XInput.
// A deferred host action is valid for this Begin Step only.
inline unsigned interactionFrame=0;
inline bool awaitingHost=false;
inline void BeginInteractionFrame() {petAction=0; ++interactionFrame; awaitingHost=true;}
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
    int gearSlot=-1;
    int feat=-1;
    int favorite=-1;
    int options=-1;
    bool quickGear=false;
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
void ValidateShares(yyc::CInstance* first);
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
#ifdef COUCH_FOUR
// Guest use rechecks the selected item, the live toolbar and the shared stock.
bool BeltAvailable(yyc::CInstance* first,int item);
const char* BeltMeal(yyc::CInstance* first,int item);
// Confirmed nearby assist. Sender and target are actual seats, never panel lanes.
bool GivePotion(yyc::CInstance* first,int sender,int target);
#endif
bool ConsumeArrow(yyc::CInstance* first);
std::string Label(yyc::CInstance* first, int item);
std::string ValueLabel(yyc::CInstance* first,int item);
std::vector<std::string> DescriptionLines(int item,bool gear=false);
void DrawIcon(yyc::CInstance* world,int item,double x,double y,double size);
bool BagStep(yyc::CInstance* first, const couch_input::Pad& pad, unsigned frames,int owner=2);
}  // namespace coop::couch_items
