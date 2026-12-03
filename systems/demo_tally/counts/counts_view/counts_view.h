#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_VIEW_COUNTS_VIEW_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_VIEW_COUNTS_VIEW_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum { COUNTS_VIEW_SHAPE_ANSWER = 1 };

enum { COUNTS_VIEW_KEY_COUNTER = 1, COUNTS_VIEW_KEY_TOTAL = 2, COUNTS_VIEW_KEY_AMOUNT = 3, COUNTS_VIEW_KEY_TEXT = 4 };

extern const ev_module counts_view_module;

#endif
