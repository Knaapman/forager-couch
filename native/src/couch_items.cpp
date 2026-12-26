#include "party_seats.h"
#ifdef COUCH_FOUR
#include "party_rules.h"
#endif
#include "couch_stations.h"
#include "couch_items.h"
#include "couch_hold.h"
#include "couch_place.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include "couch.h"
#include "couch_craft.h"
#include "couch_trade.h"
#include "couch_build.h"
#include "couch_land.h"
#include "couch_home.h"
#include "couch_input.h"
#include "gui.h"
#include "log.h"
#include "puppet.h"

namespace coop::couch_items {
namespace {
using namespace yyc;
bool InEncounter() {
#ifdef COUCH_FOUR
    return party::Fighting();
#else
    return false;
#endif
}
constexpr int kDrops = 281;              // parResource
constexpr int kGear = 0x535;            // character.cpp: gearCurrent
constexpr uint32_t kMenu = 0x00835040; // IsMenuOpen()
constexpr uint32_t kCollect = 0x00FF5580; // parResource Other_10
int hostId = kNoOne;
unsigned frames = 0;
unsigned hint = 0;
PackTap guestTap;
int focusId = kNoOne;
unsigned focusFrame=0;
int focusRoom=-1,focusObject=-1;
double focusX=0,focusY=0,focusReach=0;
struct FocusSample {
    double x=0,y=0,ax=0,ay=0;
    bool hostBusy=false;
};
FocusSample sampled;
struct ActionCue {
    int id=kNoOne,object=-1,room=-1;
    unsigned frame=0;
};
ActionCue lastCue;
std::string focusText;
int interactionDelay = 0, transitionDelay = 0;
enum class Interaction { Station, Animal, Talk, Beet, Treasure, Puzzle, Bell, Bookcase, Wardrobe, Museum, Door, BossKey, Frozen };
Interaction focusKind=Interaction::Station;
struct Offer {
    int owner=2;
    Interaction kind=Interaction::Station;
    int id=-1,object=-1,item=-1,amount=0,room=-1,bundle=-1;
    double x=0,y=0;
    ULONGLONG end=0,shownAt=0;
    unsigned epoch=0,shownFrame=0,roster=party::revision;
    int primarySlot=-1,guestSlot=-1;
    bool shown=false;
    std::string text;
    // The GUI issues one receipt per visible sample. The next Step must
    // see that exact sample, including after a slow frame or controller swap.
    void Acknowledge() {
        shown=true;
        shownFrame=frames;
        shownAt=GetTickCount64();
    }
    bool Visible(unsigned sample) const {
        return shown && shownFrame==sample && GetTickCount64()-shownAt<=250;
    }
    bool operator==(const Offer& o) const {
        return owner==o.owner && kind==o.kind && id==o.id && object==o.object && item==o.item && amount==o.amount &&
               room==o.room && bundle==o.bundle && x==o.x && y==o.y;
    }
};
Offer pendingUse;
void ExpireOffer() {
    if(pendingUse.id>0 && (pendingUse.roster!=party::revision || pendingUse.epoch!=couch_input::FocusEpoch() ||
       GetTickCount64()>=pendingUse.end)) pendingUse={};
}
int dialogueWait=0;
unsigned dialogueEpoch=0,dialogueRoster=0;
int dialogueSeat=2;
void AwaitDialogue() {
    dialogueWait=8;
    dialogueEpoch=couch_input::FocusEpoch();
    dialogueSeat=party::Seat();
    dialogueRoster=party::revision;
}
double harvestX = 0, harvestY = 0;
int harvestWindow = 0;
bool automatic = false;
int waitForMenu = 0, buildDelay = 0, tabsLeft = 0, tabsOwner = 0;
bool stationOpening=false;
bool hostReady=false, hadGuestPanel=false, menuPending=false;
int hostMenuWait=0, focusDelay=0;
bool landRequest=false;
// X opens only the private map. If it is unavailable, the next full
// menu request may go to Land until this player navigates or exits.
struct MapFallback {
    bool active=false;
    unsigned epoch=0,roster=0;
};
MapFallback fallback[party::capacity];
// Keep only selections while the engine owns the screen. No inventory
// contents, placement cursor, charge, held gesture or borrowed GML handle.
struct ReturnPanel {
    int owner=0,host=-1,room=-1;
    int build=-1,tile=-1,station=-1,trade=-1;
    PackMark pack;
    bool seen=false;
    int quiet=0;
};
ReturnPanel interrupted;
void Remember(int owner,CInstance* first) {
    if(!first || !BagOpen(owner)) return;
    interrupted={};
    int blueprint=couch_build::Selected(owner);
    if(auto cursor=couch_place::Focus(owner)) {
        // A shared action invalidates any pending placement. Save just
        // its blueprint so we can return to the same picker row safely.
        RValue structure{};
        const int id=int(GetBuiltinReal(cursor,va::YYVar_id));
        const bool ok=GetVar(id,0x836,&structure) && IsNumber(structure);
        const double index=ok?ToReal(structure):-1;
        Free(&structure);
        if(!(index>=1 && index<=65535 && index==std::floor(index))) return;
        blueprint=int(index);
    }
    interrupted.owner=owner;
    interrupted.host=int(GetBuiltinReal(first,va::YYVar_id));
    interrupted.room=int(GetBuiltinReal(first,va::YYVar_room));
    interrupted.build=blueprint;
    interrupted.tile=couch_land::Selection(owner);
    interrupted.station=couch_craft::Bookmark(owner);
    interrupted.trade=couch_trade::Bookmark(owner);
    interrupted.pack=BookmarkBag(owner);
}
bool ReturnToPanel(CInstance* first,CInstance* second,const couch_input::Pad& guest,bool native,bool sideWasOpen) {
    if(!interrupted.owner) return false;
    const int who=interrupted.owner;
    const auto& pad=who==1?couch_input::Primary():guest;
    if(!pad.connected || home::Data().hp<=0 || couch::P1Down() ||
       interrupted.host!=int(GetBuiltinReal(first,va::YYVar_id)) ||
       interrupted.room!=int(GetBuiltinReal(first,va::YYVar_room)) ||
       BagOpen(who) || (pad.pressed & XINPUT_GAMEPAD_Y) || (!sideWasOpen && (pad.pressed & XINPUT_GAMEPAD_B))) {
        interrupted={};
        return false;
    }
    if(native) {interrupted.seen=true;interrupted.quiet=0;return false;}
    if(couch_input::SharedMenu() || hostMenuWait) return false;
    // Cancel an unfulfilled request and let any deliberate gameplay input win.
    if(!interrupted.seen || pad.down || std::hypot(pad.x,pad.y)>.2 || std::hypot(pad.rx,pad.ry)>.2) {
        interrupted={};
        return false;
    }
    if(++interrupted.quiet<3) return false;
    const auto mark=interrupted;
    interrupted={};
    bool ok=false;
    if(mark.build>=0) {
        ok=couch_build::Resume(first,who,mark.build);
        if(ok && mark.tile>=0) couch_land::Resume(first,who,mark.tile);
    } else if(mark.station>0) {
        ok=couch_craft::Resume(first,who==1?first:second,who,mark.station);
    } else if(mark.trade>0) {
        ok=couch_trade::Resume(first,who==1?first:second,who,mark.trade);
    } else ok=ResumeBag(first,who,mark.pack);
    if(ok && who==1) couch_input::Personal(true,true);
    if(ok) Log("couch: resumed private panel for P%d",who);
    return ok && who==2;
}
int CursorObject(CInstance* p) {
    static int cursor = -2;
    if (cursor == -2) {
        RValue name = String("objNewBuilding"), result{};
        cursor = CallBuiltin("asset_get_index",p,1,&name,&result) ? int(ToReal(result)) : -1;
        Free(&result);
        Free(&name);
    }
    return cursor;
}
bool Placing(CInstance* p) {
    const int cursor=CursorObject(p);
#ifdef COUCH_FOUR
    const int own=couch_place::Count();
#else
    const int own=int(couch_place::Active(1))+int(couch_place::Active(2));
#endif
    if(cursor>=0 && own) return CallReal(p,"instance_number",{double(cursor)})>own;
    return cursor >= 0 && CallReal(p,"instance_exists",{double(cursor)}) != 0;
}
const char* hintText = "";
#ifdef COUCH_FOUR
unsigned rosterSeen=0;
party::GuestBank couch_itemsframesSeats(frames,hint,guestTap,focusId,focusFrame,focusRoom,focusObject,
    focusX,focusY,focusReach,sampled,lastCue,focusText,interactionDelay,focusKind,pendingUse,
    harvestX,harvestY,harvestWindow,hintText,interrupted,hadGuestPanel,rosterSeen);
#endif

int Id(CInstance* p) { return static_cast<int>(GetBuiltinReal(p, va::YYVar_id)); }

void Hint(const char* label, unsigned ticks) {
    hintText = label;
    hint = ticks;
}

bool Menu(CInstance* p) {
    RValue value{};
    At<ScriptFn>(kMenu)(p, p, &value, 0, nullptr);
    const bool open = ToReal(value) != 0;
    Free(&value);
    return open;
}

// Keep ownership on the saved character. Only copy numbers into the puppet's own arrays,
// never alias GameMaker handles, containers, or toolbar lists between characters.
int GearLength(CInstance* self, int id) {
    RValue gear{}, length{};
    if (GetVar(id, kGear, &gear) && (gear.kind & kKindMask) == kArray)
        CallBuiltin("array_length_1d", self, 1, &gear, &length);
    const int size = static_cast<int>(ToReal(length));
    Free(&length);
    Free(&gear);
    return size;
}

void MirrorGear(CInstance* first, CInstance* second) {
    const int a = Id(first), b = Id(second);
    const int n = (std::min)({128, GearLength(first, a), GearLength(second, b)});
    for (int i = 0; i < n; ++i) {
        RValue value{};
        if (GetVarAt(a, kGear, i, &value) && IsNumber(value) && std::isfinite(ToReal(value))) {
            RValue copy = Real(ToReal(value));
            SetVarAt(b, kGear, i, &copy);
        }
        Free(&value);
    }
}

CInstance* Nearby(CInstance* p, int kind, double reach, double ax=0, double ay=0) {
    const double x = GetBuiltinReal(p, va::YYVar_x), y = GetBuiltinReal(p, va::YYVar_y);
    const double raw=CallReal(p,"instance_nearest",{x+ax,y+ay,double(kind)});
    if(!(raw>0 && raw<2147483647 && raw==std::floor(raw))) return nullptr;
    const int id=int(raw);
    CInstance* target = id > 0 ? FindInstance(id) : nullptr;
    if (!target || IsDeactivated(target)) return nullptr;
    const double dx = GetBuiltinReal(target, va::YYVar_x) - x, dy = GetBuiltinReal(target, va::YYVar_y) - y;
    return dx * dx + dy * dy <= reach * reach ? target : nullptr;
}

// Drops appear during the death animation. Briefly look around the defeated
// target as well, so drops at pickaxe reach do not all drift to P1 first.
CInstance* Loot(CInstance* p) {
    if (harvestWindow>0) {
        --harvestWindow;
        const double ax=harvestX-GetBuiltinReal(p,va::YYVar_x);
        const double ay=harvestY-GetBuiltinReal(p,va::YYVar_y);
        if (std::hypot(ax,ay)<42) {
            if (CInstance* drop=Nearby(p,kDrops,43,ax,ay)) {
                if (std::hypot(GetBuiltinReal(drop,va::YYVar_x)-harvestX,
                               GetBuiltinReal(drop,va::YYVar_y)-harvestY)<=14)
                    return drop;
            }
        }
    }
    return frames%3==0 ? Nearby(p,kDrops,18) : nullptr;
}

// Restrict User 1 to structures with the actual interaction event. In particular,
// skip portals and avoid opening another global transition from the second avatar.
std::string Station(CInstance* target) {
    RValue arg=Real(GetBuiltinReal(target,va::YYVar_object_index)), name{};
    CallBuiltin("object_get_name",target,1,&arg,&name);
    const auto type=ToString(name);
    Free(&name);
    const auto* e=stations::Match(int(arg.real),type);
    return e ? e->label : std::string{};

}

// A bridge or floor can be the nearest structure to every step on a
// crowded island. Probe the surrounding tiles, deduplicate actors and
// keep the best unobstructed candidate for this particular player.
bool PersonalStation(CInstance* target) {
    return couch_craft::Supports(target) || couch_trade::Supports(target);
}
bool InspectStation(CInstance* first,CInstance* target,int owner) {
    if(couch_trade::Supports(target)) return couch_trade::Inspect(first,target,owner);
    return couch_craft::Inspect(first,target,owner);
}
const char* CheckAction(CInstance* first,CInstance* actor,CInstance* target,Offer& out);
bool HostWorldAction() {
    const auto& pad=couch_input::Primary();
    return !pad.connected || (!BagOpen(1) && (pad.down&XINPUT_GAMEPAD_A));
}
bool HeldStation(int object);
CInstance* QuickStation(CInstance* p,const couch_input::Pad& pad,bool quickOnly=true) {
    if(!p || GetBuiltinReal(p,va::YYVar_room)!=kRoomGame) return nullptr;
    const double mag=std::hypot(pad.rx,pad.ry);
    const bool aimed=mag>.25;
    const double ax=aimed?pad.rx/mag:0.,ay=aimed?pad.ry/mag:0.;
    const double x=GetBuiltinReal(p,va::YYVar_x),y=GetBuiltinReal(p,va::YYVar_y);
    CInstance* best=nullptr;
    double score=1e6;
    int seen[10]{}, count=0;
    auto probe=[&](double u,double v) {
        auto* candidate=Nearby(p,obj::parStructure,stations::kPrivateSearch,u,v);
        if(!candidate) return;
        const int id=Id(candidate);
        if(std::find(seen,seen+count,id)!=seen+count) return;
        seen[count++]=id;
        if(quickOnly) {
            if(!PersonalStation(candidate) || !stations::Reachable(p,id,
               GetBuiltinReal(candidate,va::YYVar_x),GetBuiltinReal(candidate,va::YYVar_y))) return;
        } else {
            Offer current;
            if(CheckAction(FindInstance(hostId),p,candidate,current) ||
               (HeldStation(current.object) && HostWorldAction())) return;
        }
        const double dx=GetBuiltinReal(candidate,va::YYVar_x)-x;
        const double dy=GetBuiltinReal(candidate,va::YYVar_y)-y;
        if(aimed && ax*dx+ay*dy < -4) return;
        const double d=std::hypot(dx-23*ax,dy-23*ay);
        if(d<score) { best=candidate;score=d; }
    };
    if(aimed) probe(23*ax,23*ay);
    for(int u=-1;u<=1;++u) for(int v=-1;v<=1;++v) probe(24*u,24*v);
    return best;
}
bool ReadFlag(CInstance* target,int field,bool missing=false) {
    RValue flag{};
    const bool found=GetVar(Id(target),field,&flag);
    const bool result=found?(IsNumber(flag) || (flag.kind&kKindMask)==kBool) && ToReal(flag)==1:missing;
    Free(&flag);
    return result;
}
// Objects with free User 1 interactions in puzzles.cpp and dungeons.cpp.
// Keys and doors need the shared character. Never run these as a puppet.
const char* Piece(int object) {
    switch(object) {
    case 164:case 182:return "press pillar";
    case 180:return "turn symbol";
    case 181:return "turn rune";
    case 190:case 205:return "light brazier";
    case 191:return "ring bell";
    case 193:return "push cube";
    case 200:return "turn mirror";
    case 207:return "light lantern";
    default:return nullptr;
    }
}
// Upstream interior_plans.inc identifies these objects. Use their native
// Other_11 interactions only in the matching rooms, never the doors, walls,
// display shelves or a generic socket. Museum donations stay in objSocketMenu.
constexpr int kBookcase=186,kWardrobe=166,kBundle=172,kArchaeologist=53,kExit=276;
// objMuseumBundle Step_0 assigns y = Wave(ystart, ystart - 4, ...).
// Use the original pedestal for distance, collision and both confirmations.
constexpr uint32_t kYStart=0x01AD8BA8; // upstream dungeons.cpp, kYYVarYstart
constexpr double kDisplayReach=44, kDisplayWave=4.01;
bool InteriorTarget(int room,int parent) {
    if(room==22) return parent==kBookcase || parent==151;
    if(room==23) return parent==kWardrobe;
    if(room==24) return parent==kBundle || parent==47 || parent==150;
    return false;
}
int BundleNumber(CInstance* target,bool reward) {
    // progress.cpp: eight columns, indexed by bundle.number. A reward
    // chest carries completeBundle instead (chests.cpp).
    RValue v{};
    const double n=GetVar(Id(target),reward?0x129:0x6AF,&v) && IsNumber(v) ? ToReal(v) : -1;
    Free(&v);
    return n>=0 && n<8 && std::floor(n)==n ? int(n) : -1;
}
// Museum displays have separate parSolid pedestals around the bundle's
// centre. Check the visible edge of this display, then accept only a solid
// contained in that same 64-pixel footprint. Never ignore a room wall.
bool DisplayBase(CInstance* actor,double hit,double x,double y,double tx,double ty) {
    if(!(hit>0 && hit<2147483647 && hit==std::floor(hit))) return false;
    auto* base=FindInstance(int(hit));
    if(!base || IsDeactivated(base) || GetBuiltinReal(base,va::YYVar_object_index)!=271) return false;
    const double l=GetBuiltinReal(base,va::YYVar_bbox_left),r=GetBuiltinReal(base,va::YYVar_bbox_right);
    const double t=GetBuiltinReal(base,va::YYVar_bbox_top),b=GetBuiltinReal(base,va::YYVar_bbox_bottom);
    if(!(l>=tx-33 && l<=r && r<=tx+33 && t>=ty-33 && t<=b && b<=ty+33)) return false;
    const double edgeX=std::clamp(x,tx-34,tx+34),edgeY=std::clamp(y,ty-34,ty+34);
    if(x==edgeX && y==edgeY) return true;
    return CallReal(actor,"collision_line",{x,y,edgeX,edgeY,271,1,1})<=0;
}
double NumericField(CInstance* instance,int slot) {
    RValue value{};
    const double n=GetVar(Id(instance),slot,&value) && IsNumber(value)
        ?ToReal(value):std::numeric_limits<double>::quiet_NaN();
    Free(&value);
    return n;
}
// Only two-way entrances with their own Other_11 in Steam 4.1.9. The
// game owns the fade, save and return position. Never substitute room_goto
// or invoke a dungeon gate, Void portal, boss door or transition object.
constexpr int kTower=210,kGalaxyExit=211;
const char* DoorName(int room,int object) {
    if(room>=18 && room<=21) return object==kGalaxyExit?"leave galaxy":nullptr;
    if(room!=kRoomGame)
        return object==kExit && (couch::IsInterior(room) || (room>=14 && room<=17))
            ?"leave together":nullptr;
    switch(object) {
        case 165:return "druid tree";
        case 171:return "museum";
        case 185:return "wizard tower";
        case 192:return "ancient tomb";
        case 197:return "skull maze";
        case 198:return "crystal cave";
        case 203:return "fire temple";
        case kTower:return "galaxy tower";
        default:return nullptr;
    }
}
// Tower Step_1 pairs four destinations with their dungeon and gear IDs.
// Step_0 requires GearGet(gear,2)==noone. The return portal instead
// waits for TrueInstanceExists(objTreasureChest) to be false. Do not
// enter an unconfigured tower or leave an unclaimed reward behind.
int GalaxyRoute(CInstance* target,int object) {
    constexpr uint32_t gearGet=0x006CA490,trueExists=0x004D04A0;
    if(!ReadFlag(target,0x8CA)) return -1;
    if(object==kGalaxyExit) {
        RValue chest=Real(150),answer{};
        RValue* args[]={&chest};
        At<ScriptFn>(trueExists)(target,target,&answer,1,args);
        const bool clear=(IsNumber(answer) || (answer.kind&kKindMask)==kBool) && ToReal(answer)==0.;
        Free(&answer);
        return clear?kRoomGame:-1;
    }
    const double room=NumericField(target,0x68D);
    if(!(room>=18 && room<=21 && room==std::floor(room)) ||
       NumericField(target,0x68C)!=room-14 || NumericField(target,0x690)!=room+11) return -1;
    RValue gear=Real(room+11),column=Real(2),answer{};
    RValue* args[]={&gear,&column};
    At<ScriptFn>(gearGet)(target,target,&answer,2,args);
    const bool clear=IsNumber(answer) && ToReal(answer)==kNoOne;
    Free(&answer);
    return clear?int(room):-1;
}
bool TravelReady(CInstance* first) {
    // Let P1's simultaneous A and active panels take priority. Never start
    // a second trip while objTransition or objZoneLoader is already active.
    return !InEncounter() && !transitionDelay && couch_input::Primary().connected && !BagOpen(1) && !couch::P1Down() && home::Data().hp>0 && !dialogueWait &&
        !(couch_input::Primary().down & XINPUT_GAMEPAD_A) &&
        CallReal(first,"instance_exists",{287.})==0 &&
        CallReal(first,"instance_exists",{324.})==0;
}
// In 4.1.9 objBossKey is a familiar, not a stack of inventory keys. Its
// Other_11 attaches it to PlayerFind(). objDungeonDoor Step_0 accepts that
// follower automatically. Never set follow, consume a key or force a gate.
constexpr int kBossKey=75,kFollow=0x435,kFreeze=0x443,kIceChest=153;
enum class KeyState { Unavailable, Frozen, Ready };
KeyState BossKeyState(CInstance* target) {
    if(NumericField(target,kFollow)!=kNoOne) return KeyState::Unavailable;
    const double freeze=NumericField(target,kFreeze);
    if(freeze>0 && std::isfinite(freeze)) return KeyState::Frozen;
    return freeze==0 && ReadFlag(target,0x8CA)?KeyState::Ready:KeyState::Unavailable;
}
// These critters have verified native interaction events. Cow milking
// and animal feed require their own tool-specific routes.
constexpr int kFairy=65,kTorchBug=66,kButterfly=67,kDeathMoth=68,kBugBeetle=69;
constexpr int kChicken=71,kSheep=72,kDeer=73,kPet=79;
constexpr int kEmptyBottle=112;
bool Insect(int kind) {return kind>=kTorchBug && kind<=kBugBeetle;}
// Native instance destruction can be deferred until the end of the event.
// Each guest here runs once per Begin Step. Claim a critter before its
// callback so a second guest cannot reuse a capture or heal pending removal.
bool ClaimCritter(int id) {
    static unsigned frame=0;
    static std::array<int,3> claimed{};
    if(frame!=interactionFrame) {
        frame=interactionFrame;
        claimed.fill(0);
    }
    if(id<=0 || std::find(claimed.begin(),claimed.end(),id)!=claimed.end()) return false;
    const auto empty=std::find(claimed.begin(),claimed.end(),0);
    if(empty==claimed.end()) return false;
    *empty=id;
    return true;
}
const char* AnimalLabel(int kind) {
    switch(kind) {
    case kFairy:return "fairy";
    case kTorchBug:return "torchbug";
    case kButterfly:return "butterfly";
    case kDeathMoth:return "death moth";
    case kBugBeetle:return "beetle";
    case kChicken:return "chicken";
    case kSheep:return "sheep";
    case kDeer:return "magic deer";
    default:return "pet";
    }
}
bool HasBottle(CInstance* first) {
    if(!first || IsDeactivated(first)) return false;
    RValue arg=Real(kEmptyBottle),result{};
    RValue* args[]={&arg};
    At<ScriptFn>(0x006AB090)(first,first,&result,1,args); // ItemCount
    const auto count=IsNumber(result)?ToReal(result):0.;
    Free(&result);
    return std::isfinite(count) && count>=1;
}
// Broad phase only. Native parEntity Step_2 measures the actual gap
// between collision masks. Selection size one permits up to 16 pixels.
constexpr double kAnimalReach=48.;
constexpr uint32_t kAnimalAlpha=0x01AD8790;
bool WithinInteractionGap(CInstance* actor,CInstance* target) {
    if(!(GetBuiltinReal(target,kAnimalAlpha)>0)) return false;
    RValue who=Real(Id(actor)),gap{};
    const bool within=CallBuiltin("distance_to_object",target,1,&who,&gap) &&
                      IsNumber(gap) && ToReal(gap)>=0 && ToReal(gap)<=16;
    Free(&gap);
    return within;
}
bool Animal(int kind) {
    return kind==kFairy || Insect(kind) || kind==kChicken || kind==kSheep || kind==kDeer || kind==kPet;
}
// The only native User 1 actions known to pay out immediately without
// opening a screen. Recheck a collection's reach, wall and contents below.
bool Collection(int kind) {return kind==112 || kind==125;}
bool QuickAction(int kind) {return Animal(kind) || Collection(kind);}
bool AnimalReady(CInstance* target,int kind) {
    if(Insect(kind)) return true;
    if(!Animal(kind) || !ReadFlag(target,0x8CA)) return false;
    if(kind==kPet || kind==kFairy) return true;
    const auto delay=NumericField(target,0x6DF);
    return std::isfinite(delay) && delay<=0 && !ReadFlag(target,0x856);
}
// Animals move while the focus cache is live. Check the current location
// at draw and again at activation, including newly built obstructions.
bool AnimalInReach(CInstance* actor,CInstance* target,int kind) {
    if(!actor || !target || IsDeactivated(target) ||
       GetBuiltinReal(actor,va::YYVar_room)!=kRoomGame ||
       GetBuiltinReal(target,va::YYVar_object_index)!=kind || !AnimalReady(target,kind)) return false;
    const double x=GetBuiltinReal(actor,va::YYVar_x),y=GetBuiltinReal(actor,va::YYVar_y);
    const double tx=GetBuiltinReal(target,va::YYVar_x),ty=GetBuiltinReal(target,va::YYVar_y);
    if(!(std::hypot(tx-x,ty-y)<=kAnimalReach) || !WithinInteractionGap(actor,target)) return false;
    const double solid=CallReal(actor,"collision_line",{x,y-2,tx,ty,271,1,1});
    return std::isfinite(solid) && (solid<=0 || solid==Id(target));
}
bool Ready(CInstance* target) {
    // See traps.cpp and banks.cpp. Their collection events expect a catch/payout.
    const int object=int(GetBuiltinReal(target,va::YYVar_object_index));
    if (object!=112 && object!=125) return true;
    RValue row{},length{};
    const int i=object==112?0:1;
    bool ready=false;
    if(GetVar(Id(target),object==112?0xF8:0x146,&row) && (row.kind&kKindMask)==kArray &&
       CallBuiltin("array_length_1d",target,1,&row,&length) && IsNumber(length) &&
       ToReal(length)>i) {
        const auto value=ArrayElement(&row,i);
        ready=IsNumber(value) && std::isfinite(ToReal(value)) && ToReal(value)>=i;
    }
    Free(&length);Free(&row);
    return ready;
}

constexpr int kShrine=131,kSlots=132,kBeet=167;
bool HeldStation(int object) {
    const auto* e=stations::Lookup(object);
    return e && e->route==stations::Route::Hold;
}
// Pure query for both the native P1 target and P2's aimed target.
// Read the live offer, never pay, set a timer or fire an event here.
const char* CheckAction(CInstance* first,CInstance* actor,CInstance* target,Offer& out) {
    if(!first || !actor || !target || IsDeactivated(target)) return "target unavailable";
    out.id=Id(target);
    out.object=int(GetBuiltinReal(target,va::YYVar_object_index));
    out.room=int(GetBuiltinReal(actor,va::YYVar_room));
    if(out.id<=0 || FindInstance(out.id)!=target ||
       out.room!=GetBuiltinReal(first,va::YYVar_room)) return "target unavailable";
    out.x=GetBuiltinReal(target,va::YYVar_x);
    out.y=GetBuiltinReal(target,va::YYVar_y);
    out.epoch=couch_input::FocusEpoch();
    const auto* e=stations::Lookup(out.object);
    if(!e) return "target unavailable";
    const bool special=HeldStation(out.object) || out.object==kBeet;
    if(out.room!=kRoomGame || Station(target).empty()) return "target unavailable";
    const double x=GetBuiltinReal(actor,va::YYVar_x),y=GetBuiltinReal(actor,va::YYVar_y);
    const double distance=std::hypot(x-out.x,y-out.y);
    const bool personal=e->route==stations::Route::Craft || e->route==stations::Route::Trade;
    if(personal?!stations::WithinRange(actor,target,distance):!(distance<=(out.object==kBeet?48.:38.)))
        return "move closer";
    const double wall=CallReal(actor,"collision_line",{x,y-2,out.x,out.y,271,1,1});
    if(wall!=out.id && (personal?wall!=kNoOne:(!std::isfinite(wall) || wall>0))) return "path blocked";
    if(special && !WithinInteractionGap(actor,target))
        return "move closer";
    if(out.object==kShrine) {
        const double delay=NumericField(target,0x133);
        if(!std::isfinite(delay) || delay>0) return "shrine recharging";
    }
    if(special && !ReadFlag(target,0x8CA)) return "not available yet";
    if(out.object==kSlots) {
        const double price=NumericField(target,0x139),money=NumericField(first,0x10C);
        if(!(price>0 && price<=2147483647. && price==std::floor(price)) ||
           !std::isfinite(money) || money<0) return "price unavailable";
        out.amount=int(price);
        if(money<price) return "not enough coins";
    }
    if(e->route==stations::Route::Collect && !Ready(target))
        return out.object==112?"no catch yet":"bank is empty";
    return nullptr;
}
bool ReadRequest(CInstance* target,Offer& now);
bool DisplayReach(CInstance* target,double x,double y,double tx,double ty) {
    const double anchor=GetBuiltinReal(target,kYStart);
    return std::abs(ty-anchor)<=kDisplayWave && std::hypot(tx-x,anchor-y)<=kDisplayReach;
}
bool ExitClear(CInstance* actor,double x,double y,double tx,double ty) {
    return CallReal(actor,"collision_line",{x,y-2,tx,ty,kExit,1,1})<=0;
}
FocusSample SampleFocus(CInstance* actor,const couch_input::Pad& pad) {
    const double mag=std::hypot(pad.rx,pad.ry);
    return {GetBuiltinReal(actor,va::YYVar_x),GetBuiltinReal(actor,va::YYVar_y),
        mag>.25?pad.rx/mag:0.,mag>.25?pad.ry/mag:0.,BagOpen(1) || HostWorldAction()};
}
// Keep the idle five-step scan budget, but a stick turn, movement or
// changed partner availability can invalidate the visible target sooner.
bool RefreshFocus(CInstance* actor,const couch_input::Pad& pad) {
    if(frames-focusFrame>=5 || GetBuiltinReal(actor,va::YYVar_room)!=focusRoom) return true;
    const auto now=SampleFocus(actor,pad);
    if(now.hostBusy!=sampled.hostBusy || std::hypot(now.ax-sampled.ax,now.ay-sampled.ay)>.04 ||
       std::hypot(now.x-sampled.x,now.y-sampled.y)>3.) return true;
    if(focusId<=0) return false;
    auto* target=FindInstance(focusId);
    if(!target || IsDeactivated(target)) return true;
    if(focusObject==kBossKey || focusObject==kIceChest)
        return (focusKind==Interaction::Frozen)!=(NumericField(target,kFreeze)>0);
    if(focusKind==Interaction::Animal)
        return std::hypot(GetBuiltinReal(target,va::YYVar_x)-focusX,
                          GetBuiltinReal(target,va::YYVar_y)-focusY)>3.;
    return false;
}
// P2 needs to be in reach and have a clear line. Aiming wins in crowded areas.
CInstance* Focus(CInstance* actor,const couch_input::Pad& pad) {
    const int room=int(GetBuiltinReal(actor,va::YYVar_room));
    const bool outside=room==kRoomGame;
    const bool inside=couch::IsInterior(room);
    if(!couch::IsPartyRoom(room)) return nullptr;
    const bool combat=InEncounter();
    sampled=SampleFocus(actor,pad);
    focusFrame=frames;
    focusRoom=room;
    const double ax=sampled.ax,ay=sampled.ay,x=sampled.x,y=sampled.y;
    const bool aimed=ax!=0 || ay!=0;
    CInstance* best=nullptr;
    double score=1e6;
    Interaction kind=Interaction::Station;
    CInstance* blocked=nullptr;
    Interaction blockedKind=Interaction::Station;
    std::string label,blockedLabel;
    double blockedScore=1e6;
    bool checkedBottles=false,hasBottle=false;
    for(int parent : {obj::parStructure,47,150,151,152,164,180,181,182,190,191,193,200,205,207,
                      kBookcase,kWardrobe,kBundle,165,171,185,192,197,198,203,kExit,kBossKey,kIceChest,
                      kTower,kGalaxyExit,kBeet,kChicken,kSheep,kDeer,kPet,
                      kFairy,kTorchBug,kButterfly,kDeathMoth,kBugBeetle}) {
        if(combat && parent!=obj::parStructure && !Animal(parent)) continue;
        if((Animal(parent) || parent==kBeet) && !outside) continue;
        if(parent==kBossKey && (room<14 || room>17 || interactionDelay)) continue;
        if(parent==kIceChest && room!=16) continue;
        const bool station=parent==obj::parStructure;
        const bool furnishing=parent==kBookcase || parent==kWardrobe || parent==kBundle;
        const char* door=DoorName(room,parent);
        if(door) {
            if(interactionDelay) continue;
        } else if(parent==kExit || parent==kGalaxyExit || DoorName(kRoomGame,parent)) continue;
        else if(inside) {
            if(!InteriorTarget(room,parent)) continue;
        } else if(furnishing || (!outside && (station || parent==47))) continue;
        const double reach=(Animal(parent) || parent==kBeet)?kAnimalReach:door?(outside?46.:28.):parent==kBundle?kDisplayReach+kDisplayWave:station?stations::kPrivateSearch:26.;
        auto* candidate=Nearby(actor,parent,reach,20*ax,20*ay);
        if(Animal(parent)) {
            // A resting animal may mask another animal anywhere around
            // the actor. Only fan out when the first target is unusable.
            if(!candidate && aimed) candidate=Nearby(actor,parent,reach);
            if(candidate && !AnimalInReach(actor,candidate,parent)) {
                CInstance* seen[10]={candidate};
                int count=1;
                candidate=nullptr;
                double bestDistance=1e6;
                for(int u=-1;u<=1;++u) for(int v=-1;v<=1;++v) {
                    auto* other=Nearby(actor,parent,reach,u*20.,v*20.);
                    if(!other || std::find(seen,seen+count,other)!=seen+count) continue;
                    seen[count++]=other;
                    if(!AnimalInReach(actor,other,parent)) continue;
                    const double dx=GetBuiltinReal(other,va::YYVar_x)-x;
                    const double dy=GetBuiltinReal(other,va::YYVar_y)-y;
                    const double d=std::hypot(dx-20*ax,dy-20*ay);
                    if(dx*ax+dy*ay>=-4 && d<bestDistance) {candidate=other;bestDistance=d;}
                }
            }
        } else if(!candidate && aimed) candidate=Nearby(actor,parent,reach);
        if(!candidate) continue;
        const int id=Id(candidate);
        const int object=int(GetBuiltinReal(candidate,va::YYVar_object_index));
        if(id<=0 || object<0 || (combat && !QuickAction(object))) continue;
        const double tx=GetBuiltinReal(candidate,va::YYVar_x);
        double ty=GetBuiltinReal(candidate,va::YYVar_y);
        if(door) {
            if(object!=parent || std::abs(tx-x)>20) continue;
            if(outside || parent==kGalaxyExit) {
                if(y<ty || !ReadFlag(candidate,0x8CA)) continue;
                if((parent==kTower || parent==kGalaxyExit) && GalaxyRoute(candidate,parent)<0) continue;
                // Aim at the front step, not through the whole building.
                ty=(std::min)(y,ty+16.);
            } else {
                // All seven return doors sit in the bottom parSolid wall.
                // Trace to the walkable threshold just above its top edge.
                // Their Create event sets 0x8CA to zero unlike entrances.
                if(y>ty-8.) continue;
                ty-=10.;
            }
        }
        if(parent==kBundle) {
            if(!DisplayReach(candidate,x,y,tx,ty)) continue;
            ty=GetBuiltinReal(candidate,kYStart);
        }
        if((tx-x)*ax+(ty-y)*ay < -4) continue;
        const double distance=std::hypot(tx-x-20*ax,ty-y-20*ay);
        if(distance>=score) continue;
        std::string title;
        Interaction type=Interaction::Station;
        if(door) {
            title=door;
            type=Interaction::Door;
        } else if(Animal(parent)) {
            if(object!=parent) continue;
            type=Interaction::Animal;
            title=AnimalLabel(object);
        } else if(parent==kBossKey) {
            if(object!=kBossKey) continue;
            const auto state=BossKeyState(candidate);
            if(state==KeyState::Unavailable) continue;
            type=state==KeyState::Ready?Interaction::BossKey:Interaction::Frozen;
            title=state==KeyState::Ready?"take boss key":"boss key   thaw with fire";
        } else if(parent==kIceChest) {
            if(object!=kIceChest || !ReadFlag(candidate,0x54D)) continue;
            const double freeze=NumericField(candidate,kFreeze);
            if(!(freeze>=0 && std::isfinite(freeze))) continue;
            if(freeze==0 && !ReadFlag(candidate,0x8CA)) continue;
            type=freeze>0?Interaction::Frozen:Interaction::Treasure;
            title=freeze>0?"chest   thaw with fire":"open thawed chest";
        } else if(station) {
            // A station can be replaced without moving the player.
            // Resolve its current class again before dispatching User 1.
            title=Station(candidate);
            if(title.empty()) continue;
        } else if(parent==kBeet) {
            if(object!=kBeet || !ReadFlag(candidate,0x8CA)) continue;
            type=Interaction::Beet;
            title="giant beet";
        } else if(parent==47) {
            if(inside && object!=kArchaeologist) continue;
            if(object!=47 && CallReal(actor,"object_is_ancestor",{double(object),47})!=1) continue;
            if(!ReadFlag(candidate,0x8CA,!inside)) continue;
            title=inside?"archaeologist":"talk";
            type=Interaction::Talk;
        } else if(furnishing) {
            if(object!=parent || !ReadFlag(candidate,0x8CA)) continue;
            if(object==kBundle) {
                const int number=BundleNumber(candidate,false);
                if(number<0) continue;
                title="museum bundle "+std::to_string(number+1);
                type=Interaction::Museum;
            } else if(object==kWardrobe) {
                title="p1 wardrobe";
                type=Interaction::Wardrobe;
            } else {
                title="bookcase";
                type=Interaction::Bookcase;
            }
        } else if(auto* action=Piece(parent)) {
            if(object!=parent) continue;
            if((object==180 || object==181 || object==182) && !ReadFlag(candidate,0x8CA)) continue;
            if((object==190 || object==205) && ReadFlag(candidate,0x7D8)) continue;
            type=object==191?Interaction::Bell:Interaction::Puzzle;
            title=action;
        } else {
            if(object!=parent || !ReadFlag(candidate,0x8CA) || !ReadFlag(candidate,0x54D)) continue;
            if(room==24 && BundleNumber(candidate,true)<0) continue;
            title=room==24?"museum reward":"treasure chest";
            type=Interaction::Treasure;
        }
        const auto solid=CallReal(actor,"collision_line",{x,y-2,tx,ty,271,1,1});
        if(!std::isfinite(solid) || (solid>0 && solid!=id &&
           (type!=Interaction::Museum || !DisplayBase(actor,solid,x,y-2,tx,ty)))) continue;
        if(!outside && !(CallReal(actor,"collision_line",{x,y-2,tx,ty,195,1,1})<=0)) continue;
        if(inside && !door && !ExitClear(actor,x,y,tx,ty)) continue;
        // Rank only usable targets. Keep the nearest blocked candidate for
        // an explanation when no action is possible, including indoors.
        bool unavailable=type==Interaction::Frozen;
        if(type==Interaction::Animal && Insect(object)) {
            if(!checkedBottles) {
                checkedBottles=true;
                hasBottle=HasBottle(FindInstance(hostId));
            }
            unavailable=!hasBottle;
        } else if(type==Interaction::Station || type==Interaction::Beet) {
            Offer current;
            unavailable=CheckAction(FindInstance(hostId),actor,candidate,current) ||
                        (HeldStation(object) && HostWorldAction());
        } else if(type==Interaction::Talk) {
            Offer request;
            request.id=id;
            unavailable=!ReadRequest(candidate,request);
        } else if(type==Interaction::Door || type==Interaction::BossKey) {
            auto* host=FindInstance(hostId);
            unavailable=!host || !TravelReady(host);
        }
        if(unavailable) {
            if(distance<blockedScore) {
                blocked=candidate;blockedKind=type;blockedLabel=title;blockedScore=distance;
            }
            continue;
        }
        label=title;
        kind=type;
        best=candidate;
        score=distance;
    }
    if(!best && outside && !combat) {
        if(auto* station=QuickStation(actor,pad,false)) {
            label=Station(station);
            if(!label.empty()) {best=station;kind=Interaction::Station;}
        }
    }
    if(!best && blocked) {
        best=blocked;kind=blockedKind;label=blockedLabel;
    }
    focusId=best?Id(best):kNoOne;
    if(best) {
        focusObject=int(GetBuiltinReal(best,va::YYVar_object_index));
        focusX=GetBuiltinReal(best,va::YYVar_x);
        focusY=GetBuiltinReal(best,va::YYVar_y);
        focusReach=kind==Interaction::Beet?kAnimalReach:kind==Interaction::Door?(outside?46.:28.):kind==Interaction::Station?stations::kPrivateSearch:
                   kind==Interaction::Museum?kDisplayReach+kDisplayWave:26.;
    }
    focusKind=kind;
    focusText=label;
    if(pendingUse.id!=focusId || pendingUse.room!=room || pendingUse.object!=focusObject || pendingUse.kind!=kind || kind==Interaction::Frozen) pendingUse={};
    return best;
}
// Exclusive native actions share one hold. Only the source controller
// can confirm the same live offer. Native events own all actual charges.
void HandOff(bool on,bool temporary,bool openBag);
struct Trip {
    Offer offer;
    int owner=0,held=0;
    ConfirmHold clock;
    bool opening=false;
    int service=2;
    unsigned roster=party::revision;
};
// Native travel, shrines and slots all operate on one world. Exactly one
// controller may own a hold across all guest dispatches. For a P1 request
// use the first present guest's step counter for draw receipts, even if P2
// left. No bank swaps during a hold, no state references across dispatches.
Trip trip;
int FirstGuest() {
    return party::Joined(2)?2:party::Joined(3)?3:party::Joined(4)?4:2;
}
bool OtherTravelPanel(int owner) {
#ifdef COUCH_FOUR
    const int initiator=party::Owner(owner);
    if(initiator!=1 && BagOpen(1)) return true;
    for(int seat=2;seat<=4;++seat) {
        if(seat==initiator || !party::Joined(seat)) continue;
        party::Scope scope(seat);
        if(BagOpen(2)) return true;
    }
    return false;
#else
    return BagOpen(3-owner);
#endif
}
bool ServingTrip() {
    return trip.owner && trip.service==party::Seat() && trip.roster==party::revision;
}
void CheckRoster() {
    if(trip.owner && trip.roster!=party::revision) trip={};
}
struct HostRequest {
    Offer offer;
    unsigned frame=0;
    bool edge=false;
};
HostRequest deferred;

bool Route(CInstance* first,CInstance* actor,CInstance* target,int owner,Offer& out) {
    if(!first || !actor || !target || IsDeactivated(target) ||
#ifdef COUCH_FOUR
       (party::Extended()?party::Fallen()!=0:home::Data().hp<=0) ||
#else
       home::Data().hp<=0 ||
#endif
       couch::P1Down() || BagOpen(owner) || home::SettingsOpen() ||
       couch_input::SharedMenu() || dialogueWait || NativeUI(first) ||
       CallReal(first,"instance_exists",{287.})!=0 ||
       CallReal(first,"instance_exists",{324.})!=0) return false;
    out.room=int(GetBuiltinReal(first,va::YYVar_room));
    out.id=Id(target);
    out.object=int(GetBuiltinReal(target,va::YYVar_object_index));
    out.owner=owner;
    if(HeldStation(out.object)) {
        if(CheckAction(first,actor,target,out)) return false;
        out.text="p"+std::to_string(party::Owner(owner))+"  "+"hold a   "+
            (out.object==kShrine?"shrine":"slots   "+std::to_string(out.amount)+" coins");
        return true;
    }
    out.kind=Interaction::Door;
    if(transitionDelay || OtherTravelPanel(owner)) return false;
    const auto* name=DoorName(out.room,out.object);
    if(!name || out.id<=0 || FindInstance(out.id)!=target ||
       out.room!=int(GetBuiltinReal(actor,va::YYVar_room))) return false;
    out.x=GetBuiltinReal(target,va::YYVar_x);
    out.y=GetBuiltinReal(target,va::YYVar_y);
    const double x=GetBuiltinReal(actor,va::YYVar_x),y=GetBuiltinReal(actor,va::YYVar_y);
    if(!(std::hypot(x-out.x,y-out.y)<=(out.room==kRoomGame?46.:28.))) return false;
    if(out.room==kRoomGame && !ReadFlag(target,0x8CA)) return false;
    // P1 starts from the native target, P2 from Focus. Neither may finish
    // through a newly placed wall or by drifting behind the entrance.
    const bool entry=out.room==kRoomGame || out.object==kGalaxyExit;
    if(std::abs(x-out.x)>20 || (entry ? y<out.y : y>out.y-8.)) return false;
    const double threshold=entry?(std::min)(y,out.y+16.):out.y-10.;
    const double wall=CallReal(actor,"collision_line",{x,y-2,out.x,threshold,271,1,1});
    if(!std::isfinite(wall) || (wall>0 && wall!=out.id)) return false;
    if(out.room!=kRoomGame && !(CallReal(actor,"collision_line",{x,y-2,out.x,threshold,195,1,1})<=0))
        return false;
    if(out.object==kTower || out.object==kGalaxyExit) {
        out.bundle=GalaxyRoute(target,out.object);
        if(out.bundle<0) return false;
    }
    out.epoch=couch_input::FocusEpoch();
    out.text="p"+std::to_string(party::Owner(owner))+"  "+"hold a   "+name;
    return true;
}
void StartTrip(CInstance* first,CInstance* actor,CInstance* target,int owner,int guestSlot=-1) {
    if(trip.owner) return;
    Offer request;
    pendingUse={};
    if(Route(first,actor,target,owner,request)) {
        request.primarySlot=couch_input::Primary().slot;
        request.guestSlot=guestSlot;
        trip={request,owner};
        trip.service=owner==1?FirstGuest():party::Seat();
        trip.held=trip.clock.Step(0);
    }
    else if(HeldStation(request.object)) home::Notify("action unavailable",owner);
    else if(OtherTravelPanel(owner)) home::Notify("close panels to travel",owner);
    else home::Notify("approach the doorway",owner);
}

bool ContinueTrip(CInstance* first,CInstance* second,const couch_input::Pad& guest) {
    const int owner=trip.owner;
    const auto& pad=owner==1?couch_input::Primary():guest;
    const auto& partner=owner==1?guest:couch_input::Primary();
    auto* actor=owner==1?first:second;
    auto* target=FindInstance(trip.offer.id);
    Offer now;
    // A on the other seat's private panel cannot start a second world
    // action. A competing world press still cancels either player's hold.
    const bool panel=HeldStation(trip.offer.object) && BagOpen(3-owner);
    if(!pad.connected || !partner.connected || pad.down!=XINPUT_GAMEPAD_A ||
       trip.offer.primarySlot!=couch_input::Primary().slot || (owner==2 && trip.offer.guestSlot!=guest.slot) ||
       (!panel && (partner.down&XINPUT_GAMEPAD_A)) || std::hypot(pad.x,pad.y)>couch_input::kMoveThreshold ||
       trip.offer.epoch!=couch_input::FocusEpoch() ||
       !Route(first,actor,target,owner,now) || !(now==trip.offer) ||
       (owner==2 && (Focus(second,pad)!=target || focusKind!=now.kind))) {
        trip={};
        return false;
    }
    if(home::nativeOverlayHidden) {
        trip={};
        return false;
    }
    // P1's native interaction may run before our Tick on the opening
    // edge. Publish the initial sample without advancing it in that case.
    if(!trip.offer.shown && owner==1 && (trip.opening || pad.pressed==XINPUT_GAMEPAD_A)) {
        trip.opening=false;
        return false;
    }
    if(!trip.offer.Visible(frames) || GetTickCount64()>=trip.offer.end) {
        trip={};
        return false;
    }
    trip.offer.shown=false;
    trip.held=trip.clock.Step(trip.held);
    if(!trip.held) {trip={};return false;}
    if(trip.held<60) return false;
    Log("couch: P%d confirmed native action %d at %d",party::Owner(owner),now.object,now.id);
    trip={};pendingUse={};interrupted={};
    focusId=kNoOne;focusText.clear();
    const bool travel=now.kind==Interaction::Door;
    interactionDelay=travel?75:15;
    if(travel) transitionDelay=75;
    couch_input::GuardGuestExit();
    if(owner==1) couch_input::GuardHostAction();
    PerformEvent(target,first,kEvOther,kEvUser0+1);
    if(!travel && FindInstance(hostId)==first) {
        if(owner==2) {
            if(Menu(first)) HandOff(true,true,false);
            else AwaitDialogue();
        } else if(Menu(first)) {
            Remember(2,first);
            ClosePersonal();
        }
    }
    return true;
}

bool ReadRequest(CInstance* target,Offer& now) {
    // The request browser intentionally skips some NPCs. Never mistake
    // a missing browser row for a free interaction.
    RValue row{},length{};
    bool known=false;
    if(GetVar(now.id,0x5CB,&row) && (row.kind&kKindMask)==kArray &&
       CallBuiltin("array_length_1d",target,1,&row,&length) && IsNumber(length)) {
        if(ToReal(length)==0) known=true;
        if(ToReal(length)==2) {
            const auto a=ArrayElement(&row,0),b=ArrayElement(&row,1);
            const double item=IsNumber(a)?ToReal(a):-1,qty=IsNumber(b)?ToReal(b):-1;
            if(item>=0 && item<65536 && item==std::floor(item) && qty>=1 &&
               qty<=1000000 && qty==std::floor(qty)) {
                known=true;
                now.item=int(item);now.amount=int(qty);
            }
        }
    }
    Free(&length);Free(&row);
    return known;
}

bool ConfirmEvent(CInstance* first,CInstance* target,int guestSlot) {
    Offer now;
    now.kind=focusKind;
    now.id=Id(target);
    now.object=int(GetBuiltinReal(target,va::YYVar_object_index));
    now.room=int(GetBuiltinReal(first,va::YYVar_room));
    now.x=GetBuiltinReal(target,va::YYVar_x);
    now.y=GetBuiltinReal(target,focusKind==Interaction::Museum?kYStart:va::YYVar_y);
    std::string message="a again to talk";
    if(focusKind==Interaction::BossKey) {
        if(now.object!=kBossKey || now.room<14 || now.room>17 ||
           BossKeyState(target)!=KeyState::Ready || !TravelReady(first)) {
            pendingUse={};
            if(BagOpen(1)) home::Notify("close p1 panel for key",2);
            return false;
        }
        message="a again   key follows p1";
    } else if(focusKind==Interaction::Museum) {
        now.bundle=BundleNumber(target,false);
        if(now.room!=24 || now.bundle<0) {pendingUse={};return false;}
        message="a again   open bundle "+std::to_string(now.bundle+1);
    } else if(focusKind==Interaction::Wardrobe) {
        message="a again   p1 wardrobe";
    } else if(focusKind==Interaction::Bookcase) {
        message="a again   read bookcase";
    } else if(focusKind==Interaction::Beet) {
        if(now.object!=kBeet || now.room!=kRoomGame) {pendingUse={};return false;}
        message="a again   giant beet";
    } else if(focusKind==Interaction::Talk) {
        if(!ReadRequest(target,now)) {pendingUse={};home::Notify("use p1 for this request");return false;}
        if(now.item>=0) message="a again   request "+std::to_string(now.amount)+" "+Label(first,now.item);
    } else {
        message="a again to open chest";
        if(now.room==24) {
            now.bundle=BundleNumber(target,true);
            if(now.bundle<0) {pendingUse={};return false;}
            message="a again   museum reward";
        }
        if(now.object==150) {
            // Blue dungeon rewards use the same object as a locked chest.
            // Show the actual cost and let Other_11 handle it. A changed
            // cost invalidates the displayed offer through item and amount.
            if(GetBuiltinReal(target,va::YYVar_sprite_index)!=1090) {
                now.item=110;
                now.amount=1;
                message="a again   use 1 key";
            } else if(couch::IsDungeon(now.room)) message="a again   claim reward";
        }
    }
    now.epoch=couch_input::FocusEpoch();
    now.primarySlot=couch_input::Primary().slot;
    now.guestSlot=guestSlot;
    // Unlike ContinueTrip, two-tap actions run after Tick increments frames.
    if(!(now==pendingUse) || !pendingUse.Visible(frames-1) || now.epoch!=pendingUse.epoch ||
       now.primarySlot!=pendingUse.primarySlot || now.guestSlot!=pendingUse.guestSlot ||
       GetTickCount64()>=pendingUse.end) {
        now.end=GetTickCount64()+2400;
        now.text=message;
        pendingUse=now;
        return false;
    }
    pendingUse={};
    // Let the game itself decide whether to debit any key or quest items,
    // grant rewards, and advance dialogue. Never alter quest or chest state.
    return FindInstance(now.id)==target && !IsDeactivated(target) && !Menu(first);
}

void GuestAction(CInstance* target,CInstance* second,int user=1) {
    puppet::BeginActing(couch::GuestPeer());
    __try { PerformEvent(target,second,kEvOther,kEvUser0+user); }
    __finally { puppet::EndActing(); }
}
void HealGuestFromFairy(CInstance* fairy,CInstance* second) {
    // objFairy Other_11 calls UseBottledFairy with the field fairy
    // arguments. It writes PlayerFind's native health and energy.
    // The guest HUD and saved vitals live off the puppet, so seed the
    // native fields for this event and transfer its actual restoration back.
    auto& guest=home::Data();
    if(!(guest.hp>0 && guest.hp<=guest.hpMax && guest.energy>=0 &&
         guest.energy<=guest.energyMax && std::isfinite(guest.hpMax) &&
         std::isfinite(guest.energyMax) && guest.energyMax>0)) return;
    constexpr int fields[]={slot::hp,0x576,0x1DF,0x1E2};
    const double current[]={guest.hp,guest.hpMax,guest.energy,guest.energyMax};
    double saved[4];
    for(size_t i=0;i<4;++i){
        saved[i]=NumericField(second,fields[i]);
        if(!std::isfinite(saved[i])) return;
    }
    const int id=Id(second);
    const auto roster=party::revision;
    const auto write=[&](size_t i,double value) {
        auto number=Real(value);
        SetVar(id,fields[i],&number);
    };
    for(size_t i=0;i<4;++i) write(i,current[i]);
    GuestAction(fairy,second);
    if(FindInstance(id)!=second || IsDeactivated(second)) return;
    const double healed=NumericField(second,slot::hp),restored=NumericField(second,fields[2]);
    for(size_t i=0;i<4;++i) write(i,saved[i]);
    if(roster!=party::revision || puppet::Instance(couch::GuestPeer())!=second || !(guest.hp>0)) return;
    const float hp=std::isfinite(healed)?float(std::clamp(healed,current[0],current[1])):guest.hp;
    const float energy=std::isfinite(restored)?float(std::clamp(restored,current[2],current[3])):guest.energy;
    if(hp>guest.hp || energy>guest.energy) {
        guest.hp=(std::max)(guest.hp,hp);
        guest.energy=(std::max)(guest.energy,energy);
        home::Dirty();
    }
}
void HandOff(bool on, bool temporary = false, bool openBag = false) {
    if(on && InEncounter()) return;
    if(party::Seat()>2){
        if(on) {dialogueWait=0;home::Notify("p1 controls shared menus",2);}
        return;
    }
    if(on && temporary && hostId>0) Remember(1,FindInstance(hostId));
    if(on && !temporary) interrupted={};
    if(on) ClosePersonal();
    automatic = on && temporary;
    buildDelay = tabsLeft = tabsOwner = focusDelay = 0;
    landRequest=false;
    waitForMenu = openBag ? 20 : 0;
    couch_input::SetSharedMenu(on, openBag);
    if (couch_input::SharedMenu() != on) {
        Log("couch: menu control requires a physical second controller");
        return;
    }
    Log("couch: shared player and native menus controlled by pad %d", on ? 2 : 1);
    Hint("p1 controls restored", 55);
}

// The vanilla cursor's Alarm 0 reads "structure". Its Step event owns
// collision, scaling costs, material consumption, XP and the build event.
bool Cursor(CInstance* first,CInstance* actor,int owner,int index) {
    const int cursor=CursorObject(first);
    if (!actor || cursor!=282 || index<1 || Menu(first) || Placing(first) ||
        GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) return false;
    if(couch_place::Active(owner)) return false;
    const double x=16.*std::round(GetBuiltinReal(actor,va::YYVar_x)/16.);
    const double y=16.*std::round(GetBuiltinReal(actor,va::YYVar_y)/16.);
    int id=int(CallReal(first,"instance_create_depth",{x,y,-10001.,double(cursor)}));
    auto* preview=id>0 ? FindInstance(id) : nullptr;
    if(!preview || GetBuiltinReal(preview,va::YYVar_object_index)!=cursor) return false;
    auto structure=Real(index);
    SetVar(id,0x836,&structure);
    RValue check{};
    bool assigned=GetVar(id,0x836,&check) && IsNumber(check) && ToReal(check)==index;
    Free(&check);
    if(!assigned) {
        CallReal(first,"instance_destroy",{double(id)});
        return false;
    }
    couch_place::Begin(first,id,index,owner);
    Log("couch: P%d placement cursor %d structure %d at %.1f,%.1f",owner,id,index,x,y);
    return true;
}
void BuildStep(CInstance* first,CInstance* actor,const couch_input::Pad& pad,int owner) {
    using couch_build::Action;
    auto& map=fallback[party::Owner(owner)-1];
    if(map.epoch!=couch_input::FocusEpoch() || map.roster!=party::revision ||
       (pad.pressed & ~unsigned(XINPUT_GAMEPAD_Y)) || std::hypot(pad.x,pad.y)>.45 ||
       std::hypot(pad.rx,pad.ry)>.45) map={};
    Action action;
    if(couch_land::Active(owner)) {
        if(!couch_land::Step(first,pad,owner)) return;
        action=Action::Land;
    } else {
        action=couch_build::Step(first,pad,owner);
        if(action==Action::Land){
            if(!couch_land::Open(first,owner)){
                const bool canOpen=party::Owner(owner)<=2;
                map={canOpen,couch_input::FocusEpoch(),party::revision};
                home::Notify(canOpen?"hold y 5s for full map":"p1/p2 full map",owner);
            }
            return;
        }
        if(action==Action::Full && map.active) action=Action::Land;
    }
    if(action==Action::None) return;
    if(action==Action::Place) {
        if(!Cursor(first,actor,owner,couch_build::Selected(owner))) {
            home::Notify(party::Owner(owner)>2?"p1/p2 full build":"hold y for full build",owner);
            return;
        }
        couch_build::Close(owner);
        return;
    }
    map={};
    if(party::Owner(owner)>2){home::Notify("p1/p2 full menu",owner);return;}
    if(owner==2) HandOff(true,true,true);
    else {
        Remember(2,first);
        ClosePersonal();
        couch_input::Personal(true,false);
        couch_input::FullMenu();
        hostMenuWait=18;
    }
    tabsOwner=owner;
    landRequest=action==Action::Land;
    tabsLeft=landRequest?2:1;
    buildDelay=19;
}
// Navigate from a fresh inventory. Manual navigation cancels the shortcut.
// Never synthesize any confirmation, payment or building input.
void SwitchTab(CInstance* first,const couch_input::Pad& second) {
    const auto& pad=tabsOwner==1?couch_input::Primary():second;
    if (!pad.connected || couch_input::SharedMenu()!=(tabsOwner==2) || pad.pressed ||
        std::hypot(pad.x,pad.y)>.45 || Placing(first) ||
        (!Menu(first) && !hostMenuWait && !waitForMenu)) {
        tabsLeft=focusDelay=0;
        return;
    }
    if (focusDelay) {
        if (!--focusDelay && Menu(first)) couch_land::FocusSign(first);
        return;
    }
    if (Menu(first) && --buildDelay==0) {
        couch_input::BuildTab();
        --tabsLeft;
        if(!tabsLeft && landRequest) focusDelay=20;
        buildDelay=19;
        Log("couch: P%d next build tab requested, %d left",tabsOwner,tabsLeft);
    }
}
// Take the edge before a press can dismiss a prompt. Dispatch it only after
// the normal panel and native menu checks. The other pad can keep browsing.
bool ShortcutButton(const couch_input::Pad& pad) {
    return pad.connected && pad.down==pad.pressed &&
        (pad.pressed==XINPUT_GAMEPAD_DPAD_DOWN || pad.pressed==XINPUT_GAMEPAD_DPAD_LEFT);
}
bool ShortcutPressed(const couch_input::Pad& pad,int owner) {
    return ShortcutButton(pad) && !menuPending && !dialogueWait && !hostMenuWait && (owner==1 || party::Seat()>2 || !home::SettingsOpen()) &&
        !couch_input::SharedMenu() && !BagOpen(owner) && !SideOpen(owner) &&
        interrupted.owner!=owner && (owner==1 || pendingUse.id<=0) &&
        couch::Active() && !couch::P1Down();
}
void Shortcut(CInstance* first,int owner,unsigned press) {
    if(press==XINPUT_GAMEPAD_DPAD_LEFT) {
        PackMark mark;
        mark.tools=mark.quickSkills=true;
        mark.skill=0;
        ResumeBag(first,owner,mark);
        return;
    }
    home::Notify(owner==1?HostMeal(first):Meal(first),owner);
}
bool CombatShortcut(CInstance* first,int owner,const couch_input::Pad& pad) {
    if(home::nativeOverlayHidden || home::SettingsOpen() || !pad.connected || pad.pressed!=pad.down)
        return false;
    if(pad.pressed==XINPUT_GAMEPAD_DPAD_DOWN) {
        Shortcut(first,owner,pad.pressed);
        return true;
    }
    // A held sprint or a combat chord should never generate a toast.
    if(pad.pressed==XINPUT_GAMEPAD_Y || pad.pressed==XINPUT_GAMEPAD_DPAD_UP ||
       pad.pressed==XINPUT_GAMEPAD_DPAD_LEFT || pad.pressed==XINPUT_GAMEPAD_DPAD_RIGHT ||
       pad.pressed==XINPUT_GAMEPAD_LEFT_THUMB) home::Notify("boss   down to eat",owner);
    return false;
}
}  // namespace

void SyncGear(CInstance* first,CInstance* second) {if(first && second) MirrorGear(first,second);}

bool NativeUI(CInstance* first) {return Menu(first) || Placing(first);}
bool FullScreenMenu(CInstance* first) {return first && Menu(first);}
void CancelOffer() {pendingUse={};trip={};deferred={};}
int TravelProgress() {return trip.held;}
std::string Confirmation() {
    if(trip.owner) {
        if(!ServingTrip()) return {};
        trip.offer.Acknowledge();
        trip.offer.end=GetTickCount64()+250;
        return trip.offer.text;
    }
    ExpireOffer();
    if(pendingUse.id<=0)
        return {};
    pendingUse.Acknowledge();
    return pendingUse.text;
}

// The runner has a single global UI. These independent panels never set
// its pause flags. Only an explicit request for the full menu transfers
// control. Drop both panels before a native screen or room change.
void ClosePersonal() {
    couch_craft::CancelDeferred();
    for(auto& map:fallback) map={};
    deferred={};
    trip={};
    pendingUse={};
    dialogueWait=0;
    if(BagOpen(1)) CloseBag(1);
    if(BagOpen(2)) CloseBag(2);
    hostMenuWait=0;
    hostReady=stationOpening=false;
    couch_input::Personal(false,false);
}

// Let Forager select the target and run its usual interaction checks.
// Only the native interaction path gets rerouted. LT+A and P2 already
// use Inspect directly. Holding Y explicitly calls the original event.
bool HostStation(CInstance* station) {
    CheckRoster();
    // A native event may arrive before HostStep or after control was
    // borrowed. Never fall through to a shop, quest, doorway or station.
    if(InEncounter() && couch::Active()) {
        if(!station || hostId<=0 || couch_input::SharedMenu()) return true;
        const int object=int(GetBuiltinReal(station,va::YYVar_object_index));
        if(!QuickAction(object)) return true;
        auto* host=FindInstance(hostId);
        if(!host || IsDeactivated(host) || GetBuiltinReal(host,va::YYVar_object_index)!=obj::player ||
           NativeUI(host) || home::nativeOverlayHidden || couch::P1Down() ||
           !couch_input::Primary().connected || BagOpen(1)) return true;
        if(Animal(object)) return false;
        Offer check;
        return CheckAction(host,host,station,check)!=nullptr;
    }
    if(station && hostId>0 && couch::Active() && !couch_input::SharedMenu()) {
        auto* host=FindInstance(hostId);
        const int object=int(GetBuiltinReal(station,va::YYVar_object_index));
        if(host && awaitingHost && (HeldStation(object) ||
           DoorName(int(GetBuiltinReal(host,va::YYVar_room)),object))) {
            // Defer only a native event for an exact live object. The
            // previous report can still be neutral on this input frame.
            const auto& prior=couch_input::Primary();
            Offer request;
            if(!trip.owner && (!transitionDelay || HeldStation(object)) && prior.connected && !IsDeactivated(host) &&
               !hostMenuWait && !BagOpen(1) && !couch::P1Down() && !NativeUI(host) && !dialogueWait) {
                if(Route(host,host,station,1,request)) {
                    request.primarySlot=prior.slot;
                    request.epoch=couch_input::FocusEpoch();
                    deferred={request,interactionFrame,prior.down==XINPUT_GAMEPAD_A && prior.pressed==XINPUT_GAMEPAD_A};
                } else if(HeldStation(object)) {
                    Offer check;
                    if(auto* why=CheckAction(host,host,station,check)) home::Notify(why,1);
                } else if(BagOpen(2)) home::Notify("close panels to travel",1);
            }
            return true;
        }
        if(host && (HeldStation(object) || object==112 || object==125)) {
            const auto& pad=couch_input::Primary();
            if(IsDeactivated(host) || NativeUI(host) || !pad.connected || BagOpen(1) ||
               couch::P1Down() || (home::SettingsOpen() && HeldStation(object)) || hostMenuWait || dialogueWait) return true;
            Offer check;
            if(auto* reason=CheckAction(host,host,station,check)) {
                if(pad.pressed&XINPUT_GAMEPAD_A) home::Notify(reason,1);
                return true;
            }
            if(!HeldStation(object)) return false; // native collection
            if(!trip.owner && pad.pressed==XINPUT_GAMEPAD_A && pad.down==XINPUT_GAMEPAD_A)
                StartTrip(host,host,station,1);
            return true;
        }
        if(host && DoorName(int(GetBuiltinReal(host,va::YYVar_room)),
                            int(GetBuiltinReal(station,va::YYVar_object_index)))) {
            const auto& pad=couch_input::Primary();
            if(!trip.owner && !transitionDelay && pad.connected && !couch::P1Down()) {
                if(pad.pressed==XINPUT_GAMEPAD_A && pad.down==XINPUT_GAMEPAD_A)
                    StartTrip(host,host,station,1);
                else if(pad.pressed || !(pad.down&XINPUT_GAMEPAD_A))
                    home::Notify("hold a alone to travel",1);
            }
            return true;
        }
    }
    if(!station || !hostReady || hostId<=0 || !couch::Active() || couch::P1Down() ||
       couch_input::SharedMenu() || dialogueWait || hostMenuWait ||
       BagOpen(1) || !couch_input::Primary().connected || !PersonalStation(station)) return false;
    auto* first=FindInstance(hostId);
    if(!first || IsDeactivated(first) || GetBuiltinReal(first,va::YYVar_object_index)!=obj::player ||
       NativeUI(first) || GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) return false;
    // Inspect checks the same range and wall as P2 and every later debit.
    // A denied personal interaction must not fall through to the shared UI.
    if(!InspectStation(first,station,1)) {
        home::Notify("station unavailable",1);
        return true;
    }
    stationOpening=true;
    couch_input::Personal(true,true);
    Log("couch: P1 native interact opened personal station %d",Id(station));
    return true;
}

void HostStep(CInstance* first) {
    if(!couch_build::Active(1)) fallback[0]={};
    awaitingHost=false;
    CheckRoster();
    if(InEncounter()) {
        // Cancel offers and resumable panels without resetting tracking,
        // puppet state, gear mirrors or the pickup window.
        couch_craft::CancelDeferred();
        CancelOffer();
        automatic=stationOpening=menuPending=hadGuestPanel=landRequest=false;
        dialogueWait=waitForMenu=hostMenuWait=buildDelay=tabsLeft=tabsOwner=focusDelay=0;
        interrupted={};
        // A screen already opened by Forager must remain dismissible by
        // its current owner. Deny new transfers until the encounter ends.
        const bool covered=first && (NativeUI(first) || home::nativeOverlayHidden);
        if(!covered && couch_input::SharedMenu()) couch_input::SetSharedMenu(false);
        if(BagOpen(1)) CloseBag(1);
        if(SideOpen(1)) SideStep(nullptr,{},0);
        const auto& pad=couch_input::Primary();
        hostReady=first && !couch::P1Down() && pad.connected && !covered;
        if(hostReady) CombatShortcut(first,1,pad);
        return;
    }
    const auto request=std::move(deferred);
    deferred={};
    hadGuestPanel=BagOpen(2);
    menuPending=dialogueWait>0 || hostMenuWait>0;
    const auto& pad=couch_input::Primary();
    if(dialogueWait) {
        if(!first || couch::P1Down() || dialogueEpoch!=couch_input::FocusEpoch() ||
           dialogueRoster!=party::revision || couch_input::SharedMenu()) dialogueWait=0;
        else if(Menu(first)) {
            dialogueWait=0;
            // P3/P4 can trigger an NPC or station. Only P2 can borrow
            // native controls. A delayed response must respect the source.
            if(dialogueSeat==2) { HandOff(true,true);return; }
            home::Notify("p1 controls shared menus",dialogueSeat);
        } else --dialogueWait;
    }
    if (!first || couch::P1Down() || couch_input::SharedMenu() || NativeUI(first)) {
        if(first && !couch::P1Down() && !couch_input::SharedMenu()) Remember(2,first);
        if(!first || couch::P1Down()) interrupted={};
        ClosePersonal();
        return;
    }
    if (!pad.connected) {
        couch_craft::CancelDeferred();
        if(BagOpen(1)) CloseBag(1);
        hostMenuWait=0;
        hostReady=stationOpening=false;
        couch_input::Personal(false,false);
        return;
    }
    if (!hostReady) {
        hostReady=true;
        couch_input::Personal(true,false);
        return; // the button that dismissed the native UI is already handled
    }
    if (hostMenuWait>0) { --hostMenuWait; return; }
    if(home::SettingsOpen() || dialogueWait || trip.owner) couch_craft::CancelDeferred();
    else {
        const int id=Id(first);
        couch_craft::StepDeferred(first,first,pad,1);
        if(FindInstance(id)!=first) return;
    }
    if(request.offer.id>0 && request.offer.roster==party::revision && request.frame==interactionFrame && !trip.owner &&
       request.offer.primarySlot==pad.slot && request.offer.epoch==couch_input::FocusEpoch() &&
       pad.down==XINPUT_GAMEPAD_A && (pad.pressed==XINPUT_GAMEPAD_A || (!pad.pressed && request.edge))) {
        auto* target=FindInstance(request.offer.id);
        Offer current;
        if(Route(first,first,target,1,current) && current==request.offer) {
            StartTrip(first,first,target,1);
            trip.opening=trip.owner==1;
        }
    }
    if(stationOpening) {
        // The native event can run on either side of the player's Step.
        // Consume its A through release. Never buy the first row on entry.
        if((couch_craft::Active(1) || couch_trade::Active(1)) && (pad.down & XINPUT_GAMEPAD_A) && !(pad.pressed & XINPUT_GAMEPAD_B))
            return;
        stationOpening=false;
    }
    if(couch_place::Active(1)) {
        couch_place::Step(pad,1);
    } else if (couch_build::Active(1)) {
        BuildStep(first,first,pad,1);
        if(hostMenuWait || Placing(first)) return;
    } else if(!BagOpen(1) && (pad.pressed & XINPUT_GAMEPAD_DPAD_RIGHT)) {
        if(GetBuiltinReal(first,va::YYVar_room)==kRoomGame) couch_build::Open(first,1);
        else home::Notify("build in the overworld",1);
    } else if (couch_craft::Active(1) || couch_trade::Active(1)) {
        const int id=Id(first);
        if(couch_trade::Active(1)?couch_trade::Step(first,nullptr,pad,1):couch_craft::Step(first,nullptr,pad,1)) {
            if(FindInstance(id)==first) Remember(2,first);
            ClosePersonal();return;
        }
    } else if(BagOpen(1) && (pad.pressed & XINPUT_GAMEPAD_Y)) {
        Remember(2,first);
        couch_craft::CancelDeferred();
        CloseBag(1);
        if(BagOpen(2)) CloseBag(2);
        couch_input::Personal(true,false);
        couch_input::FullMenu();
        hostMenuWait=18;
        Log("couch: P1 requested full menu");
        return;
    } else if(!BagOpen(1) && (pad.down & couch_input::kLT) && (pad.pressed & XINPUT_GAMEPAD_A)) {
        if(GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) {
            home::Notify("stations in the overworld",1);
            return;
        }
        auto station=QuickStation(first,pad);
        if(station) InspectStation(first,station,1);
        else home::Notify("move closer to a station",1);
    } else if(ShortcutPressed(pad,1)) Shortcut(first,1,pad.pressed);
    else BagStep(first,pad,frames,1);
    couch_input::Personal(true,BagOpen(1));
}

void Harvest(double x,double y) {
    harvestX=x;
    harvestY=y;
    harvestWindow=24;
}

// Called by the normal pickup event as well as manual collection. A drop can only be
// collected once. The native inventory, vault routing, coins and save retain one owner.
CInstance* SharedCollector(CInstance* other) {
    if (hostId == kNoOne || !couch::Active() || !other || other != puppet::Instance(couch::GuestPeer()))
        return nullptr;
    CInstance* owner = FindInstance(hostId);
    return owner && GetBuiltinReal(owner, va::YYVar_object_index) == obj::player ? owner : nullptr;
}

static bool GuestWorld(CInstance* first,CInstance* second,const couch_input::Pad& pad,bool combat);

bool Tick(CInstance* first, CInstance* second, const couch_input::Pad& pad) {
    if (!first || !second || !pad.connected) { Reset(); return true; }
    hostId = Id(first);
    if(!couch_build::Active(2)) fallback[party::Seat()-1]={};
#ifdef COUCH_FOUR
    if(rosterSeen!=party::revision) {
        // A reconnect may reuse the same XInput slot and puppet id.
        // Never reuse an old two-tap offer, press edge or focus receipt.
        rosterSeen=party::revision;
        guestTap={};pendingUse={};lastCue={};interrupted={};
        focusId=kNoOne;focusText.clear();focusFrame=frames-5;
    }
#endif
    if(InEncounter()) {
        // Per-seat state lives in GuestBank. Clear it here in its own
        // scope even when P2 is absent or P1 cannot currently act.
        couch_craft::CancelDeferred();
        CancelOffer();
        interrupted={};guestTap={};hint=0;
        if(BagOpen(2)) CloseBag(2);
        if(SideOpen(2)) SideStep(nullptr,{},0);
        if(!QuickAction(focusObject)) {
            focusId=kNoOne;focusText.clear();
        }
        if(interactionDelay>0) --interactionDelay;
        if(transitionDelay>0 && party::Seat()==FirstGuest()) --transitionDelay;
        if(frames++ % 60==0) MirrorGear(first,second);
        if(NativeUI(first) || home::nativeOverlayHidden || couch_input::SharedMenu()) return true;
        if(CombatShortcut(first,2,pad)) return FindInstance(hostId)!=first || Menu(first);
        return GuestWorld(first,second,pad,true);
    }
    const bool native=Menu(first);
    // Let either player tap B to open the pack. Movement, a sustained
    // press and LT+B still belong to sprint/regroup on the guest pad.
    bool openFromTap=false;
    const bool walking=std::hypot(pad.x,pad.y)>couch_input::kMoveThreshold;
    constexpr unsigned b=XINPUT_GAMEPAD_B;
    if(native || !pad.connected || !hostReady || BagOpen() || (party::Seat()==2 && home::SettingsOpen()) || trip.owner ||
       couch_input::SharedMenu() || walking || ((pad.pressed|pad.down)&~b))
        guestTap={};
    else openFromTap=guestTap.Step(pad.pressed==b,pad.down==b,(pad.released&b)!=0,
                                   pad.slot,couch_input::FocusEpoch());
    CheckRoster();
    if(ServingTrip() && ContinueTrip(first,second,pad)) return true;
    if(party::Seat()==2 || (!party::Joined(2) && party::Seat()==(party::Joined(3)?3:4)))
        couch_craft::Observe(first,second,native);
    if(!native && !menuPending && !trip.owner) {
        const int guestId=Id(second);
        couch_craft::StepDeferred(first,second,pad,2);
        if(FindInstance(hostId)!=first || FindInstance(guestId)!=second) return true;
    }
    const bool guestOwns=couch_input::SharedMenu();
    ExpireOffer();
    if(pendingUse.id>0) {
        const auto expected=pendingUse.id;
        if(pendingUse.room!=GetBuiltinReal(second,va::YYVar_room) || !FindInstance(expected) ||
           (ShortcutButton(pad) && !Focus(second,pad))) pendingUse={};
    }
    const bool shortcut=ShortcutPressed(pad,2);
    if(native || guestOwns || BagOpen() || (party::Seat()==2 && home::SettingsOpen()) || home::nativeOverlayHidden ||
       (pad.pressed & ~unsigned(XINPUT_GAMEPAD_A)) || walking) pendingUse={};
    const int sideOwner=guestOwns?1:2;
    const bool browsing=SideOpen(sideOwner);
    SideStep(first,guestOwns?couch_input::Primary():pad,native && home::Config().hud && !home::nativeOverlayHidden?sideOwner:0);
    if(browsing && !native && sideOwner==2) {couch_input::GuardGuestExit();return true;}
    if(ReturnToPanel(first,second,pad,native || Placing(first),browsing)) return true;
    if (hint) --hint;
    if (transitionDelay>0 && party::Seat()==FirstGuest()) --transitionDelay;
    if (interactionDelay>0) --interactionDelay;
    if (frames++ % 60 == 0) MirrorGear(first, second);
    if(GetBuiltinReal(first,va::YYVar_room)==kRoomGame) couch_build::Track(first);
    if(party::Seat()==(tabsOwner==1?FirstGuest():2) && (tabsLeft || focusDelay) &&
       !(tabsOwner==1 && hostMenuWait==18)) SwitchTab(first,pad);
    if(frames%15==0 && Menu(first)) couch_land::Observe(first);
    if(hostMenuWait) return true;
    if (BagOpen() && NativeUI(first)) CloseBag();
    // Extra pads never complete PanelButtons' five-second Y gate.
    // Defend the dispatch boundary as well as PartyGuest's input filter.
    // A trade preview invokes the native event before HandOff can refuse.
    if(party::Seat()>2 && BagOpen() && (pad.pressed & XINPUT_GAMEPAD_Y)){
        home::Notify("p1/p2 full menu",2);
        return true;
    }
    if(couch_place::Active(2)) {
        couch_place::Step(pad,2);
        return true;
    }
    if (couch_build::Active()) {
        BuildStep(first,second,pad,2);
        return true;
    }
    if (couch_craft::Active() || couch_trade::Active(2)) {
        const bool requested=couch_trade::Active(2)?couch_trade::Step(first,second,pad,2):
                                                      couch_craft::Step(first,second,pad);
        if(FindInstance(hostId)!=first) return true;
        if (Menu(first)) HandOff(true,true);
        else if(requested) AwaitDialogue();
        return true;
    }
    if (BagOpen()) {
        if (pad.pressed & XINPUT_GAMEPAD_Y) { HandOff(true,true,true);return true; }
        return BagStep(first, pad, frames);
    }
    if (!hadGuestPanel && (guestOwns || (!browsing && !SideOpen(2))) &&
        (pad.pressed & XINPUT_GAMEPAD_LEFT_THUMB)) {
        HandOff(!couch_input::SharedMenu());
        return true;
    }
    if (couch_input::SharedMenu()) {
        if (automatic) {
            if (Menu(first) || Placing(first)) {
                waitForMenu = 0;
            }
            else if (waitForMenu > 0) --waitForMenu;
            else HandOff(false);
        }
        return true;
    }
    if (Menu(first) || Placing(first)) return true;
    if (BagStep(first, pad, frames)) return true;
    if (openFromTap || (pad.pressed & XINPUT_GAMEPAD_Y)) {
        auto action=pad;
        action.pressed=XINPUT_GAMEPAD_DPAD_UP;
        return BagStep(first,action,frames);
    }
    if (pad.pressed & XINPUT_GAMEPAD_DPAD_RIGHT) {
        if(GetBuiltinReal(first,va::YYVar_room)==kRoomGame) couch_build::Open(first,2);
        else home::Notify("build in the overworld",2);
        return true;
    }
    if(shortcut) {
        Shortcut(first,2,pad.pressed);
        return BagOpen(2) || FindInstance(hostId)!=first || Menu(first);
    }
    return GuestWorld(first,second,pad,false);
}

static bool GuestWorld(CInstance* first,CInstance* second,const couch_input::Pad& pad,bool combat) {
    // The guest is not the engine's magnetic pickup target. Collect in a small radius
    // using the game's own event as in sync::CollectNow, including stack handling.
    if (!(pad.pressed & XINPUT_GAMEPAD_A)) {
        if (CInstance* drop = Loot(second)) {
            const int id = Id(drop);
            // The installed CollectHook routes the pickup through Pickup() exactly once.
            At<EventFn>(kCollect)(drop, second);
            if (!FindInstance(id)) Log("couch: P%d collected drop %d in shared pack",party::Seat(),id);
            return FindInstance(hostId)!=first || Menu(first);
        }
    }
    if(ServingTrip() && trip.owner==2 && !(pad.pressed & XINPUT_GAMEPAD_A)) return true;
    if(trip.owner && !ServingTrip() && (pad.pressed & XINPUT_GAMEPAD_A)) {
        // This is a world press. Personal panels above can still act.
        pendingUse={};
        home::Notify("party action in progress",2);
        return true;
    }
    if(!(pad.pressed&XINPUT_GAMEPAD_A) && !interactionDelay && RefreshFocus(second,pad)) Focus(second,pad);
    if ((pad.pressed & XINPUT_GAMEPAD_A) && !interactionDelay && !home::nativeOverlayHidden) {
        if(combat && (pad.pressed!=XINPUT_GAMEPAD_A || pad.down!=XINPUT_GAMEPAD_A)) return false;
        if (pad.down & couch_input::kLT) {
            if(GetBuiltinReal(second,va::YYVar_room)!=kRoomGame) {
                home::Notify("stations in the overworld",2);
                return true;
            }
            auto* target=Focus(second,pad);
            if(target && focusObject==kFairy && focusKind==Interaction::Animal &&
               pad.down==(couch_input::kLT|XINPUT_GAMEPAD_A) && HasBottle(first) &&
               AnimalInReach(second,target,kFairy) && FindInstance(focusId)==target &&
               ClaimCritter(focusId)) {
                focusId=kNoOne;focusText.clear();pendingUse={};interactionDelay=12;
                GuestAction(target,second,0);
                return true;
            }
            if(auto* station=QuickStation(second,pad)) {
                InspectStation(first,station,2);
                interactionDelay=15;
            } else home::Notify("move closer to a station");
            return true;
        }
        if (CInstance* structure = Focus(second,pad)) {
            if(combat && !((focusKind==Interaction::Animal && Animal(focusObject)) ||
                           (focusKind==Interaction::Station && Collection(focusObject)))) return false;
            // A simultaneous retarget and A must never operate a different
            // object from the one just advertised. Draw the new cue first.
            if(lastCue.id>0 && lastCue.frame==frames-1 && lastCue.room==focusRoom &&
               (lastCue.id!=focusId || lastCue.object!=focusObject)) {
                pendingUse={};
                return true;
            }
            if(focusKind==Interaction::Station || focusKind==Interaction::Beet) {
                Offer current;
                if(auto* reason=CheckAction(first,second,structure,current)) {
                    pendingUse={};
                    home::Notify(reason,2);
                    return true;
                }
                if(HeldStation(current.object)) {
                    if(!trip.owner && pad.pressed==XINPUT_GAMEPAD_A && pad.down==XINPUT_GAMEPAD_A &&
                       !HostWorldAction())
                        StartTrip(first,second,structure,2,pad.slot);
                    else home::Notify("hold a alone",2);
                    return true;
                }
            }
            if(focusKind==Interaction::Animal) {
                // P1 has already stepped. Never double-toggle the shared pet.
                // Product events update petDelay before usable is refreshed.
                if(pad.pressed!=XINPUT_GAMEPAD_A || pad.down!=XINPUT_GAMEPAD_A ||
                   FindInstance(focusId)!=structure || puppet::Instance(couch::GuestPeer())!=second ||
                   !AnimalInReach(second,structure,focusObject) ||
                   (focusObject==kPet && !ClaimPet(focusId))) return true;
                const int id=focusId,kind=focusObject;
                const double x=GetBuiltinReal(structure,va::YYVar_x),y=GetBuiltinReal(structure,va::YYVar_y);
                focusId=kNoOne;focusText.clear();pendingUse={};interactionDelay=12;
                if(kind==kFairy) {
                    if(!ClaimCritter(id)) return true;
                    HealGuestFromFairy(structure,second);
                } else if(Insect(kind)) {
                    if(!HasBottle(first)) {
                        home::Notify("need an empty bottle",2);
                        return true;
                    }
                    if(!ClaimCritter(id)) return true;
                    GuestAction(structure,second,0);
                } else {
                    GuestAction(structure,second);
                    if(kind!=kPet && FindInstance(id)==structure && !IsDeactivated(structure) &&
                       NumericField(structure,0x6DF)>0) Harvest(x,y);
                }
                Log("couch: P%d animal action object=%d id=%d",party::Seat(),kind,id);
                return true;
            }
            if(focusKind==Interaction::Frozen) {
                home::Notify(focusText,2);
                return true;
            }
            const bool interior=couch::IsInterior(int(GetBuiltinReal(second,va::YYVar_room)));
            if(focusKind==Interaction::Door) {
                if(pad.pressed!=XINPUT_GAMEPAD_A || pad.down!=XINPUT_GAMEPAD_A)
                    home::Notify("hold a alone to travel",2);
                else if(BagOpen(1)) home::Notify("close panels to travel",2);
                else if(!TravelReady(first)) home::Notify("wait for partner",2);
                else StartTrip(first,second,structure,2,pad.slot);
                return true;
            }
            const bool confirmation=interior || focusKind==Interaction::BossKey ||
                focusKind==Interaction::Treasure || focusKind==Interaction::Talk || focusKind==Interaction::Beet;
            if((focusKind==Interaction::Bell || focusKind==Interaction::Puzzle) &&
               (pad.pressed!=XINPUT_GAMEPAD_A || pad.down!=XINPUT_GAMEPAD_A)) {
                home::Notify("press a alone",2);
                return true;
            }
            if(confirmation && (pad.pressed!=XINPUT_GAMEPAD_A || (pad.down & ~unsigned(XINPUT_GAMEPAD_A)) ||
               GetBuiltinReal(first,va::YYVar_room)!=GetBuiltinReal(second,va::YYVar_room))) {
                pendingUse={};
                return true;
            }
            if(confirmation) {
                if(!ConfirmEvent(first,structure,pad.slot)) return true;
            }
            if(focusKind==Interaction::BossKey) {
                const int key=Id(structure);
                focusId=kNoOne;
                focusText.clear();
                interactionDelay=15;
                PerformEvent(structure,first,kEvOther,kEvUser0+1);
                if(FindInstance(hostId)==first && FindInstance(key)==structure && !IsDeactivated(structure)) {
                    const bool taken=NumericField(structure,kFollow)==hostId;
                    Log("couch: P%d boss key %d following P1 %d",party::Seat(),key,int(taken));
                    if(taken) home::Notify("boss key follows p1",2);
                }
                return true;
            }
            // P2's ordinary action stays private wherever a quick panel is
            // supported. Its Y action still opens the native recipe list.
            if(focusKind==Interaction::Station && GetBuiltinReal(first,va::YYVar_room)==kRoomGame &&
               PersonalStation(structure)) {
                if(!InspectStation(first,structure,2)) home::Notify("station unavailable",2);
                interactionDelay=12;
                return true;
            }
            interactionDelay=15;
            Log("couch: P%d interaction id=%d (%s)",party::Seat(),Id(structure),focusText.c_str());
            // Same event as stations::DebugOpen. The shared player owns the menu and pays.
            if(focusKind!=Interaction::Puzzle) {
                std::map<int,int> before;
                if(confirmation && home::Config().bags) Backpack(first,before);
                PerformEvent(structure, first, kEvOther, kEvUser0 + 1);
                if(FindInstance(hostId)!=first) return true;
                if(!before.empty()) ReconcileSpend(first,before);
            }
            else GuestAction(structure,second);
            if(FindInstance(hostId)!=first) return true;
            if (Menu(first)) HandOff(true, true);
            else if(confirmation) AwaitDialogue();
            return true;
        }
        if(!combat) Hint("aim at something nearby", 85);
    }
    return false;
}

bool BorrowedMenu() { return automatic; }
std::string Prompt() {
    if(InEncounter() || focusKind!=Interaction::Frozen || focusId<=0 || frames-focusFrame>5) return {};
    auto* target=FindInstance(focusId);
    if(!target || IsDeactivated(target) || GetBuiltinReal(target,va::YYVar_object_index)!=focusObject ||
       !(NumericField(target,kFreeze)>0)) return {};
    return focusText;
}

// Read the interaction glyph state used by parObject and parEntity.
// The runner's mutable array accessor can extend a short row, so inspect
// a borrowed element only after checking both type and length.
bool NativeCue(CInstance* target) {
    RValue row{},len{};
    bool visible=false;
    if(GetVar(Id(target),0x8D0,&row) && (row.kind&kKindMask)==kArray &&
       CallBuiltin("array_length_1d",target,1,&row,&len) && IsNumber(len) && ToReal(len)>9) {
        const auto v=ArrayElement(&row,9);
        visible=IsNumber(v) && std::isfinite(ToReal(v)) && ToReal(v)>0;
    }
    Free(&len);Free(&row);
    return visible;
}

void DrawAction(CInstance* p,CInstance* target) {
    const double x=GetBuiltinReal(target,va::YYVar_x),y=GetBuiltinReal(target,va::YYVar_y);
    const double top=GetBuiltinReal(target,va::YYVar_bbox_top);
    const double offset=focusKind==Interaction::Animal?NumericField(target,0x8CF):-1.;
    const double lift=offset>=0 && offset<=64?offset+16.:std::clamp(y-top+7.,15.,36.);
    const double cy=std::round(y-lift);
    if(!std::isfinite(x) || !std::isfinite(cy)) return;
    lastCue={focusId,focusObject,focusRoom,frames};
    if(home::RememberGlyph(x,cy,focusId)) return;
    // Only the shared camera may already have the host's glyph.
    if(!Insect(focusObject) && !couch::HostCueHidden() && NativeCue(target)) return;
    // Use the installed controller glyph for action 18. No embedded assets.
    RValue action=Real(18),index{},sheet{};
    index.kind=sheet.kind=kUndefined;
    RValue* args[]={&action};
    At<ScriptFn>(0x004E3F60)(p,p,&index,1,args);
    At<ScriptFn>(0x00789850)(p,p,&sheet,0,nullptr);
    const double frame=IsNumber(index)?ToReal(index):-1;
    const double sprite=IsNumber(sheet)?ToReal(sheet):-1;
    Free(&sheet);Free(&index);
    if(sprite>=0 && sprite<65536 && sprite==std::floor(sprite) && frame>=0 &&
       frame==std::floor(frame) && CallReal(p,"sprite_exists",{sprite})==1 &&
       frame<CallReal(p,"sprite_get_number",{sprite})) {
        const double w=CallReal(p,"sprite_get_width",{sprite});
        const double h=CallReal(p,"sprite_get_height",{sprite});
        if(w>=1 && h>=1 && w<=512 && h<=512) {
            // parEntity draws a fully raised 100px controller glyph at 1/6.
            const double scale=focusKind==Interaction::Animal && w==100 && h==100
                               ?1./6.:14./(std::max)(w,h);
            gui::SpritePart(int(sprite),int(frame),0,0,w,h,std::round(x-w*scale*.5),
                            std::round(cy-h*scale*.5),scale,scale);
            return;
        }
    }
    // A compact fallback also works if a glyph sheet changes during a swap.
    gui::Fill({x-6,cy-6,x+6,cy+6},gui::Rgb(15,23,42),.94);
    const auto& c=home::Config();
    gui::Text(x,cy,"a",.46,home::Color(party::ColorIndex(party::Seat(),c.color1,c.color2)),gui::kAlignCenter);
}

void Draw(CInstance* p) {
    ExpireOffer();
    if(!p || (InEncounter() && !QuickAction(focusObject)) || couch_input::SharedMenu() || BagOpen() || (party::Seat()==2 && home::SettingsOpen()) ||
#ifdef COUCH_FOUR
       (party::Extended() && (party::Voting() || party::Fallen() || !party::Joined(party::Seat()))) ||
#endif
       trip.owner || pendingUse.id>0 || menuPending || interactionDelay ||
       (!hint && focusText.empty()) || !couch::GuestCueAllowed(p)) return;
    if(!focusText.empty()) {
        auto* target=focusId>0?FindInstance(focusId):nullptr;
        if(!target || IsDeactivated(target) || frames-focusFrame>5 ||
           GetBuiltinReal(p,va::YYVar_room)!=focusRoom ||
           GetBuiltinReal(target,va::YYVar_object_index)!=focusObject) return;
        if(focusKind==Interaction::Animal) {
            if(AnimalInReach(p,target,focusObject) &&
               (!Insect(focusObject) || HasBottle(FindInstance(hostId)))) DrawAction(p,target);
            return;
        }
        if(GetBuiltinReal(target,va::YYVar_x)!=focusX ||
           std::abs(GetBuiltinReal(target,va::YYVar_y)-focusY)>4 ||
           std::hypot(GetBuiltinReal(p,va::YYVar_x)-focusX,
                      GetBuiltinReal(p,va::YYVar_y)-focusY)>focusReach ||
           focusKind==Interaction::Frozen) return;
        if(focusKind==Interaction::Station || focusKind==Interaction::Beet) {
            Offer current;
            if(CheckAction(FindInstance(hostId),p,target,current) ||
               (HeldStation(current.object) && HostWorldAction())) return;
        }
        else if(focusKind==Interaction::Door) {
            auto* host=FindInstance(hostId);
            Offer route;
            if(!host || !TravelReady(host) || !Route(host,p,target,2,route)) return;
        } else {
            // Focus is cached between scans. Recheck mutable state and
            // occlusion before promising a live action on the next press.
            const double x=GetBuiltinReal(p,va::YYVar_x),y=GetBuiltinReal(p,va::YYVar_y)-2;
            const double ty=focusKind==Interaction::Museum?GetBuiltinReal(target,kYStart):GetBuiltinReal(target,va::YYVar_y);
            if(couch::IsInterior(focusRoom) && !ExitClear(p,x,y+2,focusX,ty)) return;
            if(focusKind==Interaction::Museum &&
               !DisplayReach(target,x,y+2,focusX,GetBuiltinReal(target,va::YYVar_y))) return;
            const auto solid=CallReal(p,"collision_line",{x,y,focusX,ty,271,1,1});
            if(!std::isfinite(solid) || (solid>0 && solid!=focusId &&
               (focusKind!=Interaction::Museum || !DisplayBase(p,solid,x,y,focusX,ty)))) return;
            if(focusRoom!=kRoomGame && !(CallReal(p,"collision_line",{x,y,focusX,ty,195,1,1})<=0)) return;
            if(focusKind==Interaction::BossKey) {
                auto* host=FindInstance(hostId);
                if(!host || !TravelReady(host) || BossKeyState(target)!=KeyState::Ready) return;
            } else if(focusKind==Interaction::Talk) {
                Offer request;
                request.id=focusId;
                if(!ReadFlag(target,0x8CA,focusRoom==kRoomGame) || !ReadRequest(target,request)) return;
            } else if(focusKind==Interaction::Treasure) {
                if(!ReadFlag(target,0x8CA) || !ReadFlag(target,0x54D) ||
                   (focusObject==kIceChest && NumericField(target,kFreeze)!=0) ||
                   (focusRoom==24 && BundleNumber(target,true)<0)) return;
            } else if(focusKind==Interaction::Museum) {
                if(!ReadFlag(target,0x8CA) || BundleNumber(target,false)<0) return;
            } else if(focusKind==Interaction::Bookcase || focusKind==Interaction::Wardrobe ||
                      focusObject==180 || focusObject==181 || focusObject==182) {
                if(!ReadFlag(target,0x8CA)) return;
            } else if((focusObject==190 || focusObject==205) && ReadFlag(target,0x7D8)) return;
        }
        DrawAction(p,target);
        return;
    }
    if(!home::Config().hud || frames<215) return;
    const double x=GetBuiltinReal(p,va::YYVar_x),y=GetBuiltinReal(p,va::YYVar_y)-36;
    gui::Text(x,y,hintText,.29,gui::kWhite,gui::kAlignCenter);
}

void Reset(bool keepGoals) {
    interrupted={};
    SideStep(nullptr,{},0);
    ClosePersonal();
    if(keepGoals) {
        couch_craft::SuspendTracking();
        couch_build::SuspendTracking();
    } else {
        couch_craft::Reset();
        couch_build::ClearTracking();
    }
    couch_trade::Reset();
    CloseBag();
    focusText.clear();
    focusRoom=-1;
    lastCue={};
    pendingUse={};
    focusKind=Interaction::Station;
    focusId=kNoOne;
    hadGuestPanel=menuPending=false;
    transitionDelay=interactionDelay=dialogueWait=0;
    BeginInteractionFrame();
    harvestWindow=0;
    couch_input::SetSharedMenu(false);
    hostId = kNoOne;
    automatic = false;
    guestTap={};
    frames = hint = buildDelay = tabsOwner = tabsLeft = focusDelay = 0;
    landRequest=false;
    couch_land::Reset();
}
}  // namespace coop::couch_items
