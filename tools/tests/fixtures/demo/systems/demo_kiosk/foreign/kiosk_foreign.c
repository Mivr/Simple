#include "systems/demo_kiosk/foreign/kiosk_foreign.h"

#include "systems/demo_tally/counts/catalog/counts_catalog.h"

static const ev_entry *const kiosk_foreign_entries[] = {&counts_add_entry, &counts_added_entry, &counts_refused_entry};

const ev_catalog kiosk_foreign = {
    .name = "kiosk.foreign",
    .scope = KIOSK_FOREIGN_SCOPE,
    .entries = kiosk_foreign_entries,
    .entry_count = sizeof kiosk_foreign_entries / sizeof kiosk_foreign_entries[0],
};
