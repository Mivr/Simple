#include "lib/rt/evdecl/evdecl.h"

#include <stddef.h>

static const ev_field ev_rt_step_refused_fields[] = {
    {.name = "at_seq", .scalar = EV_U64, .offset = offsetof(ev_step_refused, at_seq), .count = 1},
    {.name = "origin_seq", .scalar = EV_U64, .offset = offsetof(ev_step_refused, origin_seq), .count = 1},
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(ev_step_refused, reason), .count = 1,
     .bounded = true, .low = EV_REFUSED_UNDECLARED_EMIT, .high = EV_REFUSED_SEAL_BROKEN},
    {.name = "module", .scalar = EV_U16, .offset = offsetof(ev_step_refused, module), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(ev_step_refused, kind), .count = 1},
    {.name = "emit_kind", .scalar = EV_U16, .offset = offsetof(ev_step_refused, emit_kind), .count = 1},
    {.name = "origin_system", .scalar = EV_U16, .offset = offsetof(ev_step_refused, origin_system), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(ev_step_refused, reserved),
     .count = 6},
};

static const ev_field ev_rt_started_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(ev_started, starts), .count = 1},
};

const ev_entry ev_rt_step_refused_entry = {
    .name = "rt.step_refused", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(ev_step_refused),
    .fields = ev_rt_step_refused_fields,
    .field_count = sizeof ev_rt_step_refused_fields / sizeof ev_rt_step_refused_fields[0]};

const ev_entry ev_rt_started_entry = {
    .name = "rt.started", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(ev_started),
    .fields = ev_rt_started_fields, .field_count = sizeof ev_rt_started_fields / sizeof ev_rt_started_fields[0]};

static const ev_entry *const ev_rt_entries[] = {&ev_rt_step_refused_entry, &ev_rt_started_entry};

const ev_catalog ev_rt_catalog = {
    .name = "rt",
    .scope = EV_SCOPE_RUNTIME,
    .entries = ev_rt_entries,
    .entry_count = sizeof ev_rt_entries / sizeof ev_rt_entries[0],
};
