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
