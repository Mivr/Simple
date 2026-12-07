#include "lib/rt/evplan/tests/fixtures/fixtures.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void evplan_fix_handle(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

void evplan_fix_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_field counts_add_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_add, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_add, counter), .count = 1, .bounded = true,
     .low = 1, .high = 1000},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_add, amount), .count = 1, .bounded = true,
     .low = -1000, .high = 1000},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(counts_add, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 32},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_add, reserved), .count = 6},
};

static const ev_field counts_added_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_added, ticket), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(counts_added, total), .count = 1, .bounded = true,
     .low = -5000, .high = 5000},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_added, counter), .count = 1, .bounded = true,
     .low = 1, .high = 64},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_added, reserved),
     .count = 1},
};

static const ev_field counts_refused_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_refused, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_refused, counter), .count = 1},
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(counts_refused, reason), .count = 1, .bounded = true,
     .low = 1, .high = 2},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(counts_refused, reserved),
     .count = 1},
};

static const ev_field roll_present_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(roll_present, starts), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(roll_present, system), .count = 1, .bounded = true,
     .low = 1, .high = 16},
    {.name = "base", .scalar = EV_U16, .offset = offsetof(roll_present, base), .count = 1},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(roll_present, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 32},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(roll_present, reserved),
     .count = 1},
};

static const ev_field desk_ask_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_ask, request), .count = 1, .bounded = true,
     .low = 0, .high = 255},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(desk_ask, counter), .count = 1},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(desk_ask, amount), .count = 1},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(desk_ask, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 32},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(desk_ask, reserved), .count = 2},
};

static const ev_field desk_waiting_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_waiting, request), .count = 1, .bounded = true,
     .low = 0, .high = 255},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(desk_waiting, reserved),
     .count = 1},
};

static const ev_field desk_answer_fields[] = {
    {.name = "total", .scalar = EV_I64, .offset = offsetof(desk_answer, total), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(desk_answer, counter), .count = 1},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_answer, request), .count = 1, .bounded = true,
     .low = 0, .high = 255},
    {.name = "outcome", .scalar = EV_U16, .offset = offsetof(desk_answer, outcome), .count = 1, .bounded = true,
     .low = 1, .high = 5},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(desk_answer, reserved), .count = 6},
};

static const ev_field mark_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(fix_mark, value), .count = 1},
};

const ev_entry evplan_counts_add_entry = {
    .name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_add),
    .fields = counts_add_fields, .field_count = sizeof counts_add_fields / sizeof counts_add_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = 32};

const ev_entry evplan_counts_added_entry = {
    .name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_added),
    .fields = counts_added_fields, .field_count = sizeof counts_added_fields / sizeof counts_added_fields[0]};

const ev_entry evplan_counts_refused_entry = {
    .name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_refused),
    .fields = counts_refused_fields, .field_count = sizeof counts_refused_fields / sizeof counts_refused_fields[0]};

const ev_entry evplan_roll_present_entry = {
    .name = "roll.present", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(roll_present),
    .fields = roll_present_fields, .field_count = sizeof roll_present_fields / sizeof roll_present_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = 32};

const ev_entry evplan_desk_ask_entry = {
    .name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_ask),
    .fields = desk_ask_fields, .field_count = sizeof desk_ask_fields / sizeof desk_ask_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = 32};

const ev_entry evplan_desk_waiting_entry = {
    .name = "desk.waiting", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_waiting),
    .fields = desk_waiting_fields, .field_count = sizeof desk_waiting_fields / sizeof desk_waiting_fields[0]};

const ev_entry evplan_desk_answer_entry = {
    .name = "desk.answer", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_answer),
    .fields = desk_answer_fields, .field_count = sizeof desk_answer_fields / sizeof desk_answer_fields[0]};

const ev_entry evplan_money_sale_entry = {.name = "money.sale", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(fix_mark), .fields = mark_fields, .field_count = 1};

const ev_entry evplan_money_note_entry = {.name = "money.note", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(fix_mark), .fields = mark_fields, .field_count = 1};

const ev_entry evplan_bank_paid_entry = {.name = "bank.paid", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(fix_mark), .fields = mark_fields, .field_count = 1};

const ev_entry evplan_bank_slip_entry = {.name = "bank.slip", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(fix_mark), .fields = mark_fields, .field_count = 1};

const ev_entry evplan_bank_stub_entry = {.name = "bank.stub", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                  .fixed_bytes = sizeof(fix_mark), .fields = mark_fields, .field_count = 1};

static const ev_entry *const roll_entries[] = {&evplan_roll_present_entry};

const ev_catalog evplan_roll_library = {.name = "roll", .scope = EV_SCOPE_LIBRARY, .entries = roll_entries, .entry_count = 1};

static const ev_catalog *const listed_roll[] = {&evplan_roll_library};

static const ev_entry *const counts_entries[] = {
    &evplan_counts_add_entry, &evplan_counts_added_entry, &evplan_counts_refused_entry, &evplan_roll_present_entry};

const ev_catalog evplan_counts_catalog = {.name = "tally.counts", .scope = 1, .entries = counts_entries, .entry_count = 4,
                                   .libraries = listed_roll, .library_count = 1};

static const ev_entry *const desk_entries[] = {
    &evplan_desk_ask_entry, &evplan_desk_waiting_entry, &evplan_desk_answer_entry, &evplan_roll_present_entry};

const ev_catalog evplan_desk_catalog = {.name = "kiosk.desk", .scope = 1, .entries = desk_entries, .entry_count = 4,
                                 .libraries = listed_roll, .library_count = 1};

static const ev_entry *const foreign_entries[] = {&evplan_counts_add_entry, &evplan_counts_added_entry, &evplan_counts_refused_entry};

const ev_catalog evplan_kiosk_foreign_catalog = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                          .entries = foreign_entries, .entry_count = 3};

static const ev_entry *const stock_entries[] = {&evplan_roll_present_entry};

const ev_catalog evplan_stock_catalog = {.name = "depot.stock", .scope = 1, .entries = stock_entries, .entry_count = 1,
                                  .libraries = listed_roll, .library_count = 1};

static const ev_entry *const money_entries[] = {&evplan_money_sale_entry, &evplan_money_note_entry, &evplan_roll_present_entry};

const ev_catalog evplan_money_catalog = {.name = "money.money", .scope = 1, .entries = money_entries, .entry_count = 3,
                                  .libraries = listed_roll, .library_count = 1};

static const ev_entry *const bank_entries[] = {&evplan_bank_paid_entry, &evplan_bank_slip_entry, &evplan_bank_stub_entry, &evplan_roll_present_entry};

const ev_catalog evplan_bank_catalog = {.name = "money.bank", .scope = 2, .entries = bank_entries, .entry_count = 4,
                                 .libraries = listed_roll, .library_count = 1};

const ev_entry counts_noted_entry = {.name = "counts.noted", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                     .fixed_bytes = sizeof(fix_mark), .fields = mark_fields, .field_count = 1};

static const ev_entry *const counts_noted_entries[] = {
    &evplan_counts_add_entry, &evplan_counts_added_entry, &evplan_counts_refused_entry, &evplan_roll_present_entry, &counts_noted_entry};

const ev_catalog counts_noted_catalog = {.name = "tally.counts", .scope = 1, .entries = counts_noted_entries,
                                         .entry_count = 5, .libraries = listed_roll, .library_count = 1};

static const ev_entry *const foreign_noted_entries[] = {
    &evplan_counts_add_entry, &evplan_counts_added_entry, &evplan_counts_refused_entry, &counts_noted_entry};

const ev_catalog kiosk_foreign_noted_catalog = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                                .entries = foreign_noted_entries, .entry_count = 4};

static const ev_field chain_fields[] = {
    {.name = "text_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(chain_link, text_bytes),
     .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(chain_link, reserved), .count = 1},
};

const ev_entry chain_entries[CHAIN_KINDS] = {
    {.name = "link.k0", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(chain_link),
     .fields = chain_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_TAIL_BYTES},
    {.name = "link.k1", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(chain_link),
     .fields = chain_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_TAIL_BYTES},
    {.name = "link.k2", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(chain_link),
     .fields = chain_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_TAIL_BYTES},
    {.name = "link.k3", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(chain_link),
     .fields = chain_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_TAIL_BYTES},
    {.name = "link.k4", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(chain_link),
     .fields = chain_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_TAIL_BYTES},
    {.name = "link.k5", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(chain_link),
     .fields = chain_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_TAIL_BYTES},
    {.name = "link.k6", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(chain_link),
     .fields = chain_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_TAIL_BYTES},
    {.name = "link.k7", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(chain_link),
     .fields = chain_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_TAIL_BYTES},
    {.name = "link.k8", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(chain_link),
     .fields = chain_fields, .field_count = 2, .tail = EV_TAIL_TEXT, .tail_max_bytes = CHAIN_TAIL_BYTES},
};

static const ev_entry *const chain_entry_list[] = {
    &chain_entries[0], &chain_entries[1], &chain_entries[2], &chain_entries[3], &chain_entries[4],
    &chain_entries[5], &chain_entries[6], &chain_entries[7], &chain_entries[8]};

const ev_catalog evplan_chain_catalog = {.name = "chain.link", .scope = 1, .entries = chain_entry_list,
                                  .entry_count = CHAIN_KINDS};

const ev_entry counts_blank_entry = {.name = "counts.blank", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY};

static const ev_entry *const counts_blank_entries[] = {
    &evplan_counts_add_entry, &evplan_counts_added_entry, &evplan_counts_refused_entry, &evplan_roll_present_entry, &counts_blank_entry};

const ev_catalog counts_blank_catalog = {.name = "tally.counts", .scope = 1, .entries = counts_blank_entries,
                                         .entry_count = 5, .libraries = listed_roll, .library_count = 1};

static const ev_entry *const foreign_blank_entries[] = {
    &evplan_counts_add_entry, &evplan_counts_added_entry, &evplan_counts_refused_entry, &counts_blank_entry};

const ev_catalog kiosk_foreign_blank_catalog = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                                .entries = foreign_blank_entries, .entry_count = 4};
