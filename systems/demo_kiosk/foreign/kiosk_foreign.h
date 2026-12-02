#ifndef SYSTEMS_DEMO_KIOSK_FOREIGN_KIOSK_FOREIGN_H
#define SYSTEMS_DEMO_KIOSK_FOREIGN_KIOSK_FOREIGN_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum {
    KIOSK_FOREIGN_SCOPE = EV_SCOPE_FOREIGN,
    KIOSK_FOREIGN_COUNTS_ADD = KIOSK_FOREIGN_SCOPE * EV_SCOPE_KINDS + 0,
    KIOSK_FOREIGN_COUNTS_ADDED = KIOSK_FOREIGN_SCOPE * EV_SCOPE_KINDS + 1,
    KIOSK_FOREIGN_COUNTS_REFUSED = KIOSK_FOREIGN_SCOPE * EV_SCOPE_KINDS + 2
};

extern const ev_catalog kiosk_foreign;

#endif
