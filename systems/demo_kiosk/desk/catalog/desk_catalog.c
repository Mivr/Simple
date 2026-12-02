#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"

#include "lib/mod/roll/catalog/roll_catalog.h"

static const ev_field desk_ask_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_ask, request), .count = 1,
     .bounded = true, .low = 0, .high = DESK_REQUEST_MAX},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(desk_ask, counter), .count = 1},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(desk_ask, amount), .count = 1},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(desk_ask, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = DESK_LABEL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(desk_ask, reserved), .count = 2},
};

static const ev_field desk_waiting_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_waiting, request), .count = 1,
     .bounded = true, .low = 0, .high = DESK_REQUEST_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(desk_waiting, reserved),
     .count = 1},
};

static const ev_field desk_answer_fields[] = {
    {.name = "total", .scalar = EV_I64, .offset = offsetof(desk_answer, total), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(desk_answer, counter), .count = 1},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_answer, request), .count = 1,
     .bounded = true, .low = 0, .high = DESK_REQUEST_MAX},
    {.name = "outcome", .scalar = EV_U16, .offset = offsetof(desk_answer, outcome), .count = 1,
     .bounded = true, .low = DESK_OUTCOME_ADDED, .high = DESK_OUTCOME_DUPLICATE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(desk_answer, reserved), .count = 6},
};

const ev_entry desk_ask_entry = {
    .name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_ask),
    .fields = desk_ask_fields, .field_count = sizeof desk_ask_fields / sizeof desk_ask_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DESK_LABEL_MAX};

const ev_entry desk_waiting_entry = {
    .name = "desk.waiting", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_waiting),
    .fields = desk_waiting_fields, .field_count = sizeof desk_waiting_fields / sizeof desk_waiting_fields[0]};

const ev_entry desk_answer_entry = {
    .name = "desk.answer", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_answer),
    .fields = desk_answer_fields, .field_count = sizeof desk_answer_fields / sizeof desk_answer_fields[0]};

static const ev_entry *const desk_entries[] = {
    &desk_ask_entry, &desk_waiting_entry, &desk_answer_entry, &roll_present_entry};

static const ev_catalog *const desk_libraries[] = {&roll_library};

const ev_catalog desk_catalog = {
    .name = "kiosk.desk",
    .scope = DESK_SCOPE,
    .entries = desk_entries,
    .entry_count = sizeof desk_entries / sizeof desk_entries[0],
    .libraries = desk_libraries,
    .library_count = sizeof desk_libraries / sizeof desk_libraries[0],
};
