#include "lib/mod/roll/catalog/roll_catalog.h"

static const ev_field roll_present_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(roll_present, starts), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(roll_present, system), .count = 1,
     .bounded = true, .low = 1, .high = ROLL_PRESENT_SYSTEM_MAX},
    {.name = "base", .scalar = EV_U16, .offset = offsetof(roll_present, base), .count = 1},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(roll_present, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = ROLL_PRESENT_LABEL_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(roll_present, reserved),
     .count = 1},
};

const ev_entry roll_present_entry = {
    .name = "roll.present", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(roll_present),
    .fields = roll_present_fields, .field_count = sizeof roll_present_fields / sizeof roll_present_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = ROLL_PRESENT_LABEL_MAX};

static const ev_entry *const roll_entries[] = {&roll_present_entry};

const ev_catalog roll_library = {
    .name = "roll",
    .scope = EV_SCOPE_LIBRARY,
    .entries = roll_entries,
    .entry_count = sizeof roll_entries / sizeof roll_entries[0],
};
