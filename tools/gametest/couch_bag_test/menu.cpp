#define COUCH_HOLD_FIXTURE
// Compile the actual controller dispatch separately. Every GameMaker call
// below lands in a test double; there is no image base or live game.
#include "yyc.h"
namespace yyc {
template<> ScriptFn At<ScriptFn>(uint32_t);
template<> EventFn At<EventFn>(uint32_t);
}
#include "couch_items.cpp"
bool ReadyForCollection(yyc::CInstance* object) {return coop::couch_items::Ready(object);}
bool CurrentAnimal(yyc::CInstance* p,yyc::CInstance* target,int kind) {
    return coop::couch_items::AnimalInReach(p,target,kind);
}
// Exercise the real Confirmation() seen flag without simulating object
// events. Owner zero stands for an ordinary P2 two-tap interaction.
void HudOffer(int owner) {
    using namespace coop::couch_items;
    CancelOffer();
    trip.owner=owner;
    trip.held=owner?12:0;
    auto& offer=owner?trip.offer:pendingUse;
    offer.id=12345;
    offer.epoch=couch_input::FocusEpoch();
    offer.end=GetTickCount64()+2400;
    offer.text="fixture confirmation";
}
#ifdef COUCH_FOUR
bool TravelBlockedByPanel(int lane){return coop::couch_items::OtherTravelPanel(lane);}
#endif
bool HudOfferSeen(){
    using namespace coop::couch_items;
    return trip.owner?trip.offer.shown:pendingUse.shown;
}

void AgeOffer() { coop::couch_items::pendingUse.end=0; }
