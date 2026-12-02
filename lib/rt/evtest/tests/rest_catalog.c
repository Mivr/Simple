#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/tests/rest.h"

static const ev_field knock_fields[] = {
    {.name = "count", .scalar = EV_U32, .offset = offsetof(rest_knock, count), .count = 1, .bounded = true,
     .low = 0, .high = REST_KNOCKS_MOST},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(rest_knock, reserved),
     .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(rest_note, value), .count = 1},
};

static const ev_field answer_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(wait_answer, ticket), .count = 1},
    {.name = "value", .scalar = EV_U64, .offset = offsetof(wait_answer, value), .count = 1},
};

static const ev_field settled_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(wait_settled, ticket), .count = 1},
    {.name = "value", .scalar = EV_U64, .offset = offsetof(wait_settled, value), .count = 1},
    {.name = "outcome", .scalar = EV_U16, .offset = offsetof(wait_settled, outcome), .count = 1, .bounded = true,
     .low = WAIT_ANSWERED, .high = WAIT_NO_ANSWER},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(wait_settled, reserved),
     .count = 1},
    {.name = "spare", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(wait_settled, spare), .count = 1},
};

static const ev_field took_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(rest_took, value), .count = 1},
    {.name = "seq", .scalar = EV_U64, .offset = offsetof(rest_took, seq), .count = 1},
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(rest_took, cause), .count = 1},
    {.name = "time_us", .scalar = EV_I64, .offset = offsetof(rest_took, time_us), .count = 1},
    {.name = "len", .scalar = EV_U32, .offset = offsetof(rest_took, len), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(rest_took, system), .count = 1},
    {.name = "base", .scalar = EV_U16, .offset = offsetof(rest_took, base), .count = 1},
};

const ev_entry rest_knock_entry = {.name = "rest.knock", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(rest_knock), .fields = knock_fields, .field_count = 2};

const ev_entry rest_hello_entry = {.name = "rest.hello", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(rest_note), .fields = note_fields, .field_count = 1};

const ev_entry wait_ask_entry = {.name = "rest.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                 .fixed_bytes = sizeof(rest_note), .fields = note_fields, .field_count = 1};

const ev_entry wait_request_entry = {.name = "rest.request", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(rest_note), .fields = note_fields, .field_count = 1};

const ev_entry wait_answer_entry = {.name = "rest.answer", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(wait_answer), .fields = answer_fields, .field_count = 2};

const ev_entry wait_tick_entry = {.name = "rest.tick", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(rest_note), .fields = note_fields, .field_count = 1};

const ev_entry wait_settled_entry = {.name = "rest.settled", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(wait_settled), .fields = settled_fields,
                                     .field_count = 5};

const ev_entry rest_took_entry = {.name = "rest.took", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(rest_took), .fields = took_fields, .field_count = 7};

const ev_entry dock_push_entry = {.name = "dock.push", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(rest_note), .fields = note_fields, .field_count = 1};

const ev_entry dock_sent_entry = {.name = "dock.sent", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(rest_note), .fields = note_fields, .field_count = 1};

static const ev_entry *const rest_entries[] = {&rest_knock_entry,  &rest_hello_entry,   &wait_ask_entry,
                                               &wait_request_entry, &wait_answer_entry, &wait_tick_entry,
                                               &wait_settled_entry, &rest_took_entry};
static const ev_entry *const foreign_entries[] = {&dock_sent_entry};
static const ev_entry *const dock_entries[] = {&dock_push_entry, &dock_sent_entry};

const ev_catalog tower_rest_catalog = {.name = "tower.rest", .scope = 1, .entries = rest_entries, .entry_count = 8};

const ev_catalog tower_foreign_catalog = {.name = "tower.foreign", .scope = EV_SCOPE_FOREIGN,
                                          .entries = foreign_entries, .entry_count = 1};

const ev_catalog far_dock_catalog = {.name = "far.dock", .scope = 1, .entries = dock_entries, .entry_count = 2};

const ev_kind_ref rest_kit_inputs[] = {
    {.kind = REST_KNOCK, .entry = &rest_knock_entry}, {.kind = WAIT_ASK, .entry = &wait_ask_entry},
    {.kind = WAIT_ANSWER, .entry = &wait_answer_entry}, {.kind = WAIT_TICK, .entry = &wait_tick_entry},
    {.kind = REST_SENT, .entry = &dock_sent_entry},
};

const uint16_t rest_kit_input_count = 5;
