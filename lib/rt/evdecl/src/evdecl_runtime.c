#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

static const ev_field step_refused_fields[] = {
    {"at_seq", EV_U64, EV_PLAIN, offsetof(ev_step_refused, at_seq), 1, false, 0, 0},
    {"origin_seq", EV_U64, EV_PLAIN, offsetof(ev_step_refused, origin_seq), 1, false, 0, 0},
    {"reason", EV_U16, EV_PLAIN, offsetof(ev_step_refused, reason), 1, true, 1, 10},
    {"module", EV_U16, EV_PLAIN, offsetof(ev_step_refused, module), 1, false, 0, 0},
    {"kind", EV_U16, EV_PLAIN, offsetof(ev_step_refused, kind), 1, false, 0, 0},
    {"emit_kind", EV_U16, EV_PLAIN, offsetof(ev_step_refused, emit_kind), 1, false, 0, 0},
    {"origin_system", EV_U16, EV_PLAIN, offsetof(ev_step_refused, origin_system), 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, offsetof(ev_step_refused, reserved), 6, false, 0, 0},
};

static const ev_field started_fields[] = {
    {"starts", EV_U64, EV_PLAIN, offsetof(ev_started, starts), 1, false, 0, 0},
};

const ev_entry ev_rt_step_refused_entry = {
    "rt.step_refused", EV_EXTERNAL, EV_RECORDED_ONLY, sizeof(ev_step_refused),
    step_refused_fields, sizeof step_refused_fields / sizeof step_refused_fields[0],
    EV_TAIL_NONE, 0, 0, NULL, 0,
};

const ev_entry ev_rt_started_entry = {
    "rt.started", EV_EXTERNAL, EV_RECORDED_ONLY, sizeof(ev_started),
    started_fields, sizeof started_fields / sizeof started_fields[0],
    EV_TAIL_NONE, 0, 0, NULL, 0,
};

static const ev_entry *const rt_entries[] = {&ev_rt_step_refused_entry, &ev_rt_started_entry};

const ev_catalog ev_rt_catalog = {
    "rt", EV_SCOPE_RUNTIME, rt_entries, sizeof rt_entries / sizeof rt_entries[0], NULL, 0,
};
