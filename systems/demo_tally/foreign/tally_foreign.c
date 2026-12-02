#include "systems/demo_tally/foreign/tally_foreign.h"

static const ev_entry *const tally_foreign_entries[] = {&call_request_2_entry, &endpoints_verdict_entry};

const ev_catalog tally_foreign = {
    .name = "tally.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = tally_foreign_entries,
    .entry_count = sizeof tally_foreign_entries / sizeof tally_foreign_entries[0],
};
