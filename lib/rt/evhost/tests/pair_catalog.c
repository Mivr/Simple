#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhost/tests/pair.h"

static const ev_field ask_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(desk_ask, value), .count = 1},
    {.name = "act", .scalar = EV_U16, .offset = offsetof(desk_ask, act), .count = 1, .bounded = true, .low = 0,
     .high = ACT_HIGH},
    {.name = "tail_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(desk_ask, tail_bytes),
     .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(desk_ask, reserved), .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(pair_note, value), .count = 1},
};

static const ev_field forked_fields[] = {
    {.name = "amount", .scalar = EV_U64, .offset = offsetof(pair_note, value), .count = 1},
};

const ev_entry evhost_desk_ask_entry = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                 .fixed_bytes = sizeof(desk_ask), .fields = ask_fields, .field_count = 4,
                                 .tail = EV_TAIL_TEXT, .tail_max_bytes = ASK_TAIL_MAX};

const ev_entry desk_reply_entry = {.name = "desk.reply", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(pair_note), .fields = note_fields, .field_count = 1};

const ev_entry desk_effect_entry = {.name = "desk.effect", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(pair_note), .fields = note_fields, .field_count = 1};

static const ev_entry desk_memo_entry = {.name = "desk.memo", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                         .fixed_bytes = sizeof(pair_note), .fields = note_fields, .field_count = 1};

static const ev_entry desk_forked_entry = {.name = "desk.memo", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                           .fixed_bytes = sizeof(pair_note), .fields = forked_fields,
                                           .field_count = 1};

const ev_entry desk_order_entry = {.name = "desk.order", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(pair_note), .fields = note_fields, .field_count = 1};

const ev_entry work_job_entry = {.name = "work.job", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                 .fixed_bytes = sizeof(pair_note), .fields = note_fields, .field_count = 1};

const ev_entry work_done_entry = {.name = "work.done", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(pair_note), .fields = note_fields, .field_count = 1};

const ev_entry log_mark_entry = {.name = "log.mark", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                 .fixed_bytes = sizeof(pair_note), .fields = note_fields, .field_count = 1};

static const ev_entry *const desk_entries[] = {&evhost_desk_ask_entry, &desk_reply_entry, &desk_effect_entry,
                                               &desk_order_entry, &desk_memo_entry};
static const ev_entry *const forked_entries[] = {&evhost_desk_ask_entry, &desk_reply_entry, &desk_effect_entry,
                                                 &desk_order_entry, &desk_forked_entry};
static const ev_entry *const done_entries[] = {&work_done_entry};
static const ev_entry *const work_entries[] = {&work_job_entry, &work_done_entry};
static const ev_entry *const order_entries[] = {&desk_order_entry};
static const ev_entry *const log_entries[] = {&log_mark_entry};

const ev_catalog front_desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries,
                                       .entry_count = 5};
const ev_catalog front_forked_catalog = {.name = "front.desk", .scope = 1, .entries = forked_entries,
                                         .entry_count = 5};
const ev_catalog front_foreign_catalog = {.name = "front.foreign", .scope = EV_SCOPE_FOREIGN,
                                          .entries = done_entries, .entry_count = 1};
const ev_catalog back_work_catalog = {.name = "back.work", .scope = 1, .entries = work_entries, .entry_count = 2};
const ev_catalog back_foreign_catalog = {.name = "back.foreign", .scope = EV_SCOPE_FOREIGN,
                                         .entries = order_entries, .entry_count = 1};
const ev_catalog audit_log_catalog = {.name = "audit.log", .scope = 1, .entries = log_entries, .entry_count = 1};
const ev_catalog audit_foreign_catalog = {.name = "audit.foreign", .scope = EV_SCOPE_FOREIGN,
                                          .entries = order_entries, .entry_count = 1};
