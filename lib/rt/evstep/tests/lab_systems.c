#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/tests/lab.h"

enum { STATE_GUARD_BYTES = 64, STATE_GUARD = 0x5C };

static struct {
    unsigned char before[STATE_GUARD_BYTES];
    probe_seen seen;
    unsigned char after[STATE_GUARD_BYTES];
} watch_state;

static struct {
    unsigned char before[STATE_GUARD_BYTES];
    desk_kept kept;
    unsigned char after[STATE_GUARD_BYTES];
} keep_state;

lab_memory lab_remembered;

static const ev_instance probe_instances[] = {
    {.module = &probe_act_module},
    {.module = &probe_watch_module, .state = &watch_state.seen, .state_bytes = sizeof(probe_seen)},
    {.module = &echo_call_module},
};

static const ev_instance mirror_instances[] = {{.module = &echo_call_module}};

static const ev_subsystem lab_subsystems[] = {
    {.name = "probe", .catalog = &probe_catalog, .instances = probe_instances, .instance_count = 3},
    {.name = "mirror", .catalog = &mirror_catalog, .instances = mirror_instances, .instance_count = 1},
};

static const ev_kind_ref lab_inputs[] = {{.kind = PROBE_GO, .entry = &probe_go_entry}};

const ev_system lab_system = {.name = "lab", .subsystems = lab_subsystems, .subsystem_count = 2,
                              .foreign = &lab_foreign_catalog, .inputs = lab_inputs, .input_count = 1,
                              .step_bytes = LAB_STEP_BYTES, .inbox_bytes = 4096, .inbox_inputs = 8};

const ev_system tight_system = {.name = "lab", .subsystems = lab_subsystems, .subsystem_count = 2,
                                .foreign = &lab_foreign_catalog, .inputs = lab_inputs, .input_count = 1,
                                .step_bytes = TIGHT_STEP_BYTES, .inbox_bytes = 4096, .inbox_inputs = 8};

const ev_system wide_system = {.name = "lab", .subsystems = lab_subsystems, .subsystem_count = 2,
                               .foreign = &lab_foreign_catalog, .inputs = lab_inputs, .input_count = 1,
                               .step_bytes = WIDE_STEP_BYTES, .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_instance post_instances[] = {
    {.module = &desk_keep_module, .state = &keep_state.kept, .state_bytes = sizeof(desk_kept)},
};

static const ev_subsystem post_subsystems[] = {
    {.name = "desk", .catalog = &post_desk_catalog, .instances = post_instances, .instance_count = 1},
};

static const ev_kind_ref post_inputs[] = {{.kind = POST_NOTE, .entry = &desk_note_entry}};

const ev_system post_system = {.name = "post", .subsystems = post_subsystems, .subsystem_count = 1,
                               .inputs = post_inputs, .input_count = 1, .step_bytes = POST_STEP_BYTES,
                               .inbox_bytes = 1024, .inbox_inputs = 8};

static const ev_system *const lab_systems[] = {&lab_system, &post_system};

static const ev_route lab_routes[] = {
    {.from = POST_SYSTEM, .from_kind = POST_NOTE, .into = LAB_SYSTEM, .into_kind = LAB_NOTE,
     .entry = &desk_note_entry, .backfill = false},
};

const ev_application lab_application = {.name = "lab", .systems = lab_systems, .system_count = 2,
                                        .routes = lab_routes, .route_count = 1};

static const ev_system *const wide_systems[] = {&wide_system, &post_system};

const ev_application evstep_wide_application = {.name = "wide", .systems = wide_systems, .system_count = 2,
                                         .routes = lab_routes, .route_count = 1};

static const ev_system *const tight_systems[] = {&tight_system};

const ev_application tight_application = {.name = "tight", .systems = tight_systems, .system_count = 1};

probe_seen *lab_seen_state(void) {
    return &watch_state.seen;
}

desk_kept *lab_kept_state(void) {
    return &keep_state.kept;
}

static bool all_guard(const unsigned char *bytes) {
    for (uint32_t index = 0; index < STATE_GUARD_BYTES; index++) {
        if (bytes[index] != STATE_GUARD) return false;
    }
    return true;
}

bool lab_state_guards_hold(void) {
    if (!all_guard(watch_state.before) || !all_guard(watch_state.after)) return false;
    return all_guard(keep_state.before) && all_guard(keep_state.after);
}

void lab_reset_memory(void) {
    memset(&lab_remembered, 0, sizeof lab_remembered);
    memset(watch_state.before, STATE_GUARD, sizeof watch_state.before);
    memset(watch_state.after, STATE_GUARD, sizeof watch_state.after);
    memset(keep_state.before, STATE_GUARD, sizeof keep_state.before);
    memset(keep_state.after, STATE_GUARD, sizeof keep_state.after);
}
