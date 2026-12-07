#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/loop/tests/fixture.h"
#include "lib/rt/evcat/evcat.h"

tock_state fixture_tock;
calm_state fixture_calm;
tock_state fixture_echo;
tock_state fixture_lone;
step_record step_log[STEP_LOG];
uint32_t step_log_count;
uint64_t step_total;
static uint64_t newest_seq[FIXTURE_SYSTEMS];

static const ev_field ask_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(fixture_ask, value), .count = 1},
    {.name = "act", .scalar = EV_U32, .offset = offsetof(fixture_ask, act), .count = 1, .bounded = true, .low = 0,
     .high = ACT_HIGH},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(fixture_ask, reserved),
     .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(fixture_note, value), .count = 1},
};

static const ev_field wide_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(fixture_wide, value), .count = 1},
    {.name = "mark", .scalar = EV_U64, .offset = offsetof(fixture_wide, mark), .count = 1},
    {.name = "spare", .scalar = EV_U64, .offset = offsetof(fixture_wide, spare), .count = 1},
};

static const ev_entry beat_ask_entry = {.name = "beat.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(fixture_ask), .fields = ask_fields, .field_count = 3};
static const ev_entry beat_left_entry = {.name = "beat.left", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(fixture_note), .fields = note_fields, .field_count = 1};
static const ev_entry beat_right_entry = {.name = "beat.right", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                          .fixed_bytes = sizeof(fixture_note), .fields = note_fields,
                                          .field_count = 1};
static const ev_entry beat_lost_entry = {.name = "beat.lost", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(fixture_note), .fields = note_fields, .field_count = 1};
static const ev_entry desk_ask_entry = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(fixture_ask), .fields = ask_fields, .field_count = 3};
static const ev_entry desk_done_entry = {.name = "desk.done", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(fixture_note), .fields = note_fields, .field_count = 1};
static const ev_entry desk_note_entry = {.name = "desk.note", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(fixture_note), .fields = note_fields, .field_count = 1};
static const ev_entry desk_wide_entry = {.name = "desk.wide", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(fixture_wide), .fields = wide_fields, .field_count = 3};

static const ev_entry bell_ask_entry = {.name = "bell.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(fixture_ask), .fields = ask_fields, .field_count = 3};
static const ev_entry bell_ring_entry = {.name = "bell.ring", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                         .fixed_bytes = sizeof(fixture_note), .fields = note_fields, .field_count = 1};

static const ev_entry *const beat_entries[] = {&clock_tick_entry, &beat_ask_entry, &beat_left_entry,
                                               &beat_right_entry, &beat_lost_entry};
static const ev_catalog *const beat_libraries[] = {&clock_library};
static const ev_catalog tock_beat_catalog = {.name = "tock.beat", .scope = 1, .entries = beat_entries,
                                             .entry_count = 5, .libraries = beat_libraries, .library_count = 1};
static const ev_entry *const ring_entries[] = {&clock_tick_entry};
static const ev_catalog echo_ring_catalog = {.name = "echo.ring", .scope = 1, .entries = ring_entries,
                                             .entry_count = 1, .libraries = beat_libraries, .library_count = 1};
static const ev_entry *const bell_entries[] = {&clock_tick_entry, &bell_ask_entry, &bell_ring_entry};
static const ev_catalog lone_bell_catalog = {.name = "lone.bell", .scope = 1, .entries = bell_entries,
                                             .entry_count = 3, .libraries = beat_libraries, .library_count = 1};
static const ev_entry *const desk_entries[] = {&desk_ask_entry, &desk_done_entry, &desk_note_entry,
                                               &desk_wide_entry};
static const ev_catalog calm_desk_catalog = {.name = "calm.desk", .scope = 1, .entries = desk_entries,
                                             .entry_count = 4};

static void emit_note(ev_out *out, uint16_t kind, uint64_t value) {
    fixture_note note = {.value = value};
    unsigned char *bytes = ev_reserve(out, kind, sizeof note);
    if (bytes == NULL) return;
    memcpy(bytes, &note, sizeof note);
    ev_commit(out);
}

static void beat_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    fixture_ask ask;
    (void)view;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    if (ask.act == ACT_LEFT || ask.act == ACT_BOTH) emit_note(out, TOCK_LEFT, ask.value);
    if (ask.act == ACT_RIGHT || ask.act == ACT_BOTH) emit_note(out, TOCK_RIGHT, ask.value);
    if (ask.act == ACT_LOST) emit_note(out, TOCK_LOST, ask.value);
    if (ask.act == ACT_REFUSE) (void)ev_reserve(out, TOCK_ASK, sizeof ask);
}

static void desk_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    fixture_ask ask;
    (void)view;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    if (ask.act == ACT_LEFT || ask.act == ACT_BOTH) emit_note(out, CALM_DONE, ask.value);
    if (ask.act == ACT_RIGHT || ask.act == ACT_BOTH) emit_note(out, CALM_NOTE, ask.value);
    if (ask.act == ACT_REFUSE) (void)ev_reserve(out, CALM_ASK, sizeof ask);
}

static void bell_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    fixture_ask ask;
    (void)view;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    if (ask.act == ACT_LEFT) emit_note(out, LONE_RING, ask.value);
}

static uint8_t system_of(const void *state) {
    if (state == &fixture_tock) return TOCK;
    if (state == &fixture_echo) return ECHO;
    if (state == &fixture_lone) return LONE;
    return CALM;
}

static void log_step(const void *state, const ev_head *head) {
    step_record *record;
    uint8_t system = system_of(state);
    if (head->kind == EV_KIND_STARTED || head->seq <= newest_seq[system]) return;
    newest_seq[system] = head->seq;
    step_total++;
    if (step_log_count >= STEP_LOG) return;
    record = &step_log[step_log_count++];
    record->system = system;
    for (uint16_t other = 0; other < FIXTURE_SYSTEMS; other++) {
        uint32_t count = evinbox_count(&loop_fx_host.inboxes[other]);
        record->waiting[other] = count > UINT8_MAX ? UINT8_MAX : (uint8_t)count;
    }
}

static bool tick_sound(const ev_head *head, const unsigned char *payload) {
    if (head->len != CLOCK_TICK_BYTES) return false;
    if (evcat_layout(&clock_tick_entry, payload, head->len) != EVCAT_VALID) return false;
    return evcat_values(&clock_tick_entry, payload, head->len) == EVCAT_VALID;
}

static void tock_fold(void *state, const ev_head *head, const unsigned char *payload) {
    tock_state *tock = state;
    fixture_ask ask;
    clock_tick tick;
    log_step(state, head);
    if (head->kind == EV_KIND_STARTED) tock->starts++;
    if (head->kind == TOCK_ASK) {
        memcpy(&ask, payload, sizeof ask);
        tock->asks++;
        tock->ask_sum += ask.value;
    }
    if (head->kind != TOCK_TICK) return;
    memcpy(&tick, payload, sizeof tick);
    tock->ticks++;
    tock->seconds += 1u + (uint64_t)tick.missed;
    tock->bad_ticks += tick_sound(head, payload) ? 0u : 1u;
    tock->last_time_us = head->time_us;
    tock->last_missed = tick.missed;
}

static void calm_fold(void *state, const ev_head *head, const unsigned char *payload) {
    calm_state *calm = state;
    fixture_ask ask;
    log_step(state, head);
    if (head->kind == EV_KIND_STARTED) {
        calm->starts++;
        return;
    }
    calm->inputs++;
    memcpy(&ask, payload, sizeof ask);
    calm->asks++;
    calm->ask_sum += ask.value;
}

static const ev_emit beat_emits[] = {
    {.kind = TOCK_LEFT, .most = 1, .entry = &beat_left_entry},
    {.kind = TOCK_RIGHT, .most = 1, .entry = &beat_right_entry},
    {.kind = TOCK_LOST, .most = 1, .entry = &beat_lost_entry},
};

static const ev_emit desk_emits[] = {
    {.kind = CALM_DONE, .most = 1, .entry = &desk_done_entry},
    {.kind = CALM_NOTE, .most = 1, .entry = &desk_note_entry},
};

static const ev_handler beat_handlers[] = {
    {.kind = TOCK_ASK, .least = sizeof(fixture_ask), .entry = &beat_ask_entry, .handle = beat_on_ask,
     .emits = beat_emits, .emit_count = 3},
};

static const ev_emit bell_emits[] = {
    {.kind = LONE_RING, .most = 1, .entry = &bell_ring_entry},
};

static const ev_handler bell_handlers[] = {
    {.kind = LONE_ASK, .least = sizeof(fixture_ask), .entry = &bell_ask_entry, .handle = bell_on_ask,
     .emits = bell_emits, .emit_count = 1},
};

static const ev_handler desk_handlers[] = {
    {.kind = CALM_ASK, .least = sizeof(fixture_ask), .entry = &desk_ask_entry, .handle = desk_on_ask,
     .emits = desk_emits, .emit_count = 2},
};

static const ev_fold tock_folds[] = {
    {.kind = TOCK_TICK, .least = CLOCK_TICK_BYTES, .entry = &clock_tick_entry, .fold = tock_fold},
    {.kind = TOCK_ASK, .least = sizeof(fixture_ask), .entry = &beat_ask_entry, .fold = tock_fold},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = tock_fold},
};

static const ev_fold calm_folds[] = {
    {.kind = CALM_ASK, .least = sizeof(fixture_ask), .entry = &desk_ask_entry, .fold = calm_fold},
    {.kind = CALM_WIDE, .least = sizeof(fixture_wide), .entry = &desk_wide_entry, .fold = calm_fold},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = calm_fold},
};

static const ev_fold echo_folds[] = {
    {.kind = ECHO_TICK, .least = CLOCK_TICK_BYTES, .entry = &clock_tick_entry, .fold = tock_fold},
};

static const ev_fold bell_folds[] = {
    {.kind = LONE_TICK, .least = CLOCK_TICK_BYTES, .entry = &clock_tick_entry, .fold = tock_fold},
    {.kind = LONE_ASK, .least = sizeof(fixture_ask), .entry = &bell_ask_entry, .fold = tock_fold},
};

static const ev_selector bell_selectors[] = {
    {.name = "bell.tally", .offset = 0, .bytes = sizeof(tock_state), .folds = bell_folds, .fold_count = 2},
};

static const ev_module bell_module = {.name = "bell.keeper", .handlers = bell_handlers, .handler_count = 1,
                                      .selectors = bell_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(tock_state)};

static const ev_instance bell_instances[] = {
    {.module = &bell_module, .state = &fixture_lone, .state_bytes = sizeof(tock_state)},
};

static const ev_subsystem lone_subsystems[] = {
    {.name = "bell", .catalog = &lone_bell_catalog, .instances = bell_instances, .instance_count = 1},
};

static const ev_kind_ref lone_inputs[] = {{.kind = LONE_TICK, .entry = &clock_tick_entry},
                                          {.kind = LONE_ASK, .entry = &bell_ask_entry}};
static const ev_kind_ref lone_outlets[] = {{.kind = LONE_RING, .entry = &bell_ring_entry}};

static const ev_selector ring_selectors[] = {
    {.name = "ring.tally", .offset = 0, .bytes = sizeof(tock_state), .folds = echo_folds, .fold_count = 1},
};

static const ev_module ring_module = {.name = "ring.keeper", .selectors = ring_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(tock_state)};

static const ev_instance ring_instances[] = {
    {.module = &ring_module, .state = &fixture_echo, .state_bytes = sizeof(tock_state)},
};

static const ev_subsystem echo_subsystems[] = {
    {.name = "ring", .catalog = &echo_ring_catalog, .instances = ring_instances, .instance_count = 1},
};

static const ev_kind_ref echo_inputs[] = {{.kind = ECHO_TICK, .entry = &clock_tick_entry}};

static const ev_selector beat_selectors[] = {
    {.name = "beat.tally", .offset = 0, .bytes = sizeof(tock_state), .folds = tock_folds, .fold_count = 3},
};

static const ev_selector desk_selectors[] = {
    {.name = "desk.tally", .offset = 0, .bytes = sizeof(calm_state), .folds = calm_folds, .fold_count = 3},
};

static const ev_module beat_module = {.name = "beat.keeper", .handlers = beat_handlers, .handler_count = 1,
                                      .selectors = beat_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(tock_state)};

static const ev_module desk_module = {.name = "desk.keeper", .handlers = desk_handlers, .handler_count = 1,
                                      .selectors = desk_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(calm_state)};

static const ev_instance beat_instances[] = {
    {.module = &beat_module, .state = &fixture_tock, .state_bytes = sizeof(tock_state)},
};

static const ev_instance desk_instances[] = {
    {.module = &desk_module, .state = &fixture_calm, .state_bytes = sizeof(calm_state)},
};

static const ev_subsystem tock_subsystems[] = {
    {.name = "beat", .catalog = &tock_beat_catalog, .instances = beat_instances, .instance_count = 1},
};

static const ev_subsystem calm_subsystems[] = {
    {.name = "desk", .catalog = &calm_desk_catalog, .instances = desk_instances, .instance_count = 1},
};

static const ev_kind_ref tock_inputs[] = {{.kind = TOCK_TICK, .entry = &clock_tick_entry},
                                          {.kind = TOCK_ASK, .entry = &beat_ask_entry}};
static const ev_kind_ref tock_outlets[] = {{.kind = TOCK_LEFT, .entry = &beat_left_entry},
                                           {.kind = TOCK_RIGHT, .entry = &beat_right_entry},
                                           {.kind = TOCK_LOST, .entry = &beat_lost_entry}};
static const ev_kind_ref calm_inputs[] = {{.kind = CALM_ASK, .entry = &desk_ask_entry},
                                          {.kind = CALM_WIDE, .entry = &desk_wide_entry}};
static const ev_kind_ref calm_outlets[] = {{.kind = CALM_DONE, .entry = &desk_done_entry},
                                           {.kind = CALM_NOTE, .entry = &desk_note_entry}};

static const ev_system tock_system = {
    .name = "tock", .subsystems = tock_subsystems, .subsystem_count = 1, .inputs = tock_inputs, .input_count = 2,
    .outlets = tock_outlets, .outlet_count = 3, .step_bytes = FIXTURE_STEP_BYTES,
    .inbox_bytes = FIXTURE_INBOX_BYTES, .inbox_inputs = FIXTURE_INBOX_INPUTS};

static const ev_system calm_system = {
    .name = "calm", .subsystems = calm_subsystems, .subsystem_count = 1, .inputs = calm_inputs, .input_count = 2,
    .outlets = calm_outlets, .outlet_count = 2, .step_bytes = FIXTURE_STEP_BYTES,
    .inbox_bytes = FIXTURE_INBOX_BYTES, .inbox_inputs = FIXTURE_INBOX_INPUTS};

static const ev_system echo_system = {
    .name = "echo", .subsystems = echo_subsystems, .subsystem_count = 1, .inputs = echo_inputs, .input_count = 1,
    .step_bytes = FIXTURE_STEP_BYTES, .inbox_bytes = FIXTURE_INBOX_BYTES, .inbox_inputs = ECHO_INBOX_INPUTS};

static const ev_system lone_system = {
    .name = "lone", .subsystems = lone_subsystems, .subsystem_count = 1, .inputs = lone_inputs, .input_count = 2,
    .outlets = lone_outlets, .outlet_count = 1, .step_bytes = FIXTURE_STEP_BYTES, .inbox_bytes = LONE_INBOX_BYTES,
    .inbox_inputs = LONE_INBOX_INPUTS};

static const ev_system *const fixture_systems[] = {&tock_system, &calm_system, &echo_system, &lone_system};

const ev_application loop_fixture_application = {.name = "loop", .systems = fixture_systems,
                                            .system_count = FIXTURE_SYSTEMS};

void loop_fixture_reset_states(void) {
    memset(&fixture_tock, 0, sizeof fixture_tock);
    memset(&fixture_calm, 0, sizeof fixture_calm);
    memset(&fixture_echo, 0, sizeof fixture_echo);
    memset(&fixture_lone, 0, sizeof fixture_lone);
    step_log_count = 0;
    step_total = 0;
    memset(newest_seq, 0, sizeof newest_seq);
}
