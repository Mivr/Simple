#ifndef SYSTEMS_VENUE_FOREIGN_VENUE_FOREIGN_H
#define SYSTEMS_VENUE_FOREIGN_VENUE_FOREIGN_H

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    VENUE_FOREIGN_SCOPE = EV_SCOPE_FOREIGN,
    VENUE_FOREIGN_CALL_REQUEST_1 = VENUE_FOREIGN_SCOPE * EV_SCOPE_KINDS + 0,
    VENUE_FOREIGN_ENDPOINTS_VERDICT = VENUE_FOREIGN_SCOPE * EV_SCOPE_KINDS + 1,
    VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES = VENUE_FOREIGN_SCOPE * EV_SCOPE_KINDS + 2,
    VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET = VENUE_FOREIGN_SCOPE * EV_SCOPE_KINDS + 3,
    VENUE_FOREIGN_NOTIFY_RAISE = VENUE_FOREIGN_SCOPE * EV_SCOPE_KINDS + 4,
    VENUE_FOREIGN_NOTIFY_OPENED = VENUE_FOREIGN_SCOPE * EV_SCOPE_KINDS + 5,
    VENUE_FOREIGN_NOTIFY_REJECTED = VENUE_FOREIGN_SCOPE * EV_SCOPE_KINDS + 6
};

extern const ev_catalog venue_foreign;

#endif
