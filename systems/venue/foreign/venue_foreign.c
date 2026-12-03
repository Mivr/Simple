#include "systems/venue/foreign/venue_foreign.h"

static const ev_entry *const venue_foreign_entries[] = {&call_request_1_entry, &endpoints_verdict_entry};

const ev_catalog venue_foreign = {
    .name = "venue.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = venue_foreign_entries,
    .entry_count = sizeof venue_foreign_entries / sizeof venue_foreign_entries[0],
};
