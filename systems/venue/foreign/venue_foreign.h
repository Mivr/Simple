#ifndef SYSTEMS_VENUE_FOREIGN_VENUE_FOREIGN_H
#define SYSTEMS_VENUE_FOREIGN_VENUE_FOREIGN_H

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    VENUE_FOREIGN_SCOPE = EV_SCOPE_FOREIGN,
    VENUE_FOREIGN_CALL_REQUEST_1 = VENUE_FOREIGN_SCOPE * EV_SCOPE_KINDS + 0,
    VENUE_FOREIGN_ENDPOINTS_VERDICT = VENUE_FOREIGN_SCOPE * EV_SCOPE_KINDS + 1
};

extern const ev_catalog venue_foreign;

#endif
