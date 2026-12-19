#pragma once
#include "yyc.h"

namespace coop::couch_dig {
// One swing at the standing tile. The game decides whether it can be dug.
// True indicates a native use with both actors still valid on return.
bool Use(yyc::CInstance* first,yyc::CInstance* second,int tool);
}
