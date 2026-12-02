#ifndef SYSTEMS_DEMO_TALLY_FOREIGN_TALLY_FOREIGN_H
#define SYSTEMS_DEMO_TALLY_FOREIGN_TALLY_FOREIGN_H

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    TALLY_FOREIGN_SCOPE = EV_SCOPE_FOREIGN,
    TALLY_FOREIGN_CALL_REQUEST_2 = TALLY_FOREIGN_SCOPE * EV_SCOPE_KINDS + 0,
    TALLY_FOREIGN_ENDPOINTS_VERDICT = TALLY_FOREIGN_SCOPE * EV_SCOPE_KINDS + 1
};

extern const ev_catalog tally_foreign;

#endif
