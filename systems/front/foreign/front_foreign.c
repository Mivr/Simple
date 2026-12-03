#include "systems/front/foreign/front_foreign.h"

static const ev_entry *const front_foreign_entries[] = {
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
};

const ev_catalog front_foreign = {
    .name = "front.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = front_foreign_entries,
    .entry_count = sizeof front_foreign_entries / sizeof front_foreign_entries[0],
};
