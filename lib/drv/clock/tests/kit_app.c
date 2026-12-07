#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/clock/tests/kit.h"

kit_tally kit_tallies[KIT_BINDINGS];
kit_tally kit_desk;
kit_seen_tick kit_ticks[KIT_TICK_LOG];
uint32_t kit_tick_count;
uint32_t kit_drum_every_s;
bool kit_drum_refuses;
static uint64_t newest_seq[KIT_BINDINGS];

static const ev_field ask_fields[] = {
    {.name = "after_s", .scalar = EV_U32, .offset = offsetof(kit_ask, after_s), .count = 1},
    {.name = "act", .scalar = EV_U32, .offset = offsetof(kit_ask, act), .count = 1, .bounded = true, .low = 0,
     .high = ACT_HIGH},
    {.name = "from_s", .scalar = EV_U32, .offset = offsetof(kit_ask, from_s), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(kit_ask, reserved), .count = 1},
};

static const ev_entry beat_ask_entry = {.name = "beat.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(kit_ask), .fields = ask_fields, .field_count = 4};
static const ev_entry horn_ask_entry = {.name = "horn.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(kit_ask), .fields = ask_fields, .field_count = 4};
static const ev_entry desk_ask_entry = {.name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                        .fixed_bytes = sizeof(kit_ask), .fields = ask_fields, .field_count = 4};

static const ev_catalog *const clock_libraries[] = {&clock_library};
static const ev_entry *const beat_entries[] = {&clock_tick_entry, &clock_wake_entry, &beat_ask_entry};
static const ev_catalog beat_catalog = {.name = "band.beat", .scope = 1, .entries = beat_entries, .entry_count = 3,
                                        .libraries = clock_libraries, .library_count = 1};
static const ev_entry *const drum_entries[] = {&clock_tick_entry, &clock_wake_entry};
static const ev_catalog drum_catalog = {.name = "band.drum", .scope = 2, .entries = drum_entries, .entry_count = 2,
                                        .libraries = clock_libraries, .library_count = 1};
static const ev_entry *const horn_entries[] = {&clock_tick_entry, &clock_wake_entry, &horn_ask_entry};
static const ev_catalog horn_catalog = {.name = "solo.horn", .scope = 1, .entries = horn_entries, .entry_count = 3,
                                        .libraries = clock_libraries, .library_count = 1};
static const ev_entry *const desk_entries[] = {&desk_ask_entry};
static const ev_catalog desk_catalog = {.name = "calm.desk", .scope = 1, .entries = desk_entries, .entry_count = 1};

static uint8_t binding_of(const void *state) {
    if (state == &kit_tallies[DRUM]) return DRUM;
    if (state == &kit_tallies[HORN]) return HORN;
    return BEAT;
}

static void log_tick(uint8_t binding, const ev_head *head, const clock_tick *tick) {
    if (head->seq <= newest_seq[binding]) return;
    newest_seq[binding] = head->seq;
    if (kit_tick_count >= KIT_TICK_LOG) return;
    kit_ticks[kit_tick_count].binding = binding;
    kit_ticks[kit_tick_count].tick = *tick;
    kit_tick_count++;
}

static void tally_fold(void *state, const ev_head *head, const unsigned char *payload) {
    kit_tally *tally = state;
    clock_tick tick;
    uint16_t place = head->kind % EV_SCOPE_KINDS;
    if (head->kind == EV_KIND_STARTED) tally->starts++;
    if (head->kind < EV_SCOPE_KINDS) return;
    if (place == 1) tally->wakes++;
    if (place == 2) tally->asks++;
    if (place != 0) return;
    memcpy(&tick, payload, sizeof tick);
    tally->ticks++;
    tally->seconds += 1u + (uint64_t)tick.missed;
    tally->last = tick;
    log_tick(binding_of(state), head, &tick);
}

static void desk_fold(void *state, const ev_head *head, const unsigned char *payload) {
    kit_tally *tally = state;
    (void)payload;
    if (head->kind == DESK_ASK) tally->asks++;
}

static void emit_wake(ev_out *out, uint16_t kind, uint32_t after_s, uint32_t from_s) {
    clock_wake wake = {.after_s = after_s, .from_s = from_s};
    unsigned char *bytes = ev_reserve(out, kind, sizeof wake);
    if (bytes == NULL) return;
    memcpy(bytes, &wake, sizeof wake);
    ev_commit(out);
}

static void answer_ask(const unsigned char *payload, ev_out *out, uint16_t wake_kind) {
    kit_ask ask;
    memcpy(&ask, payload, sizeof ask);
    if (ask.act == ACT_WAKE && wake_kind != 0) emit_wake(out, wake_kind, ask.after_s, ask.from_s);
    if (ask.act == ACT_REFUSE) (void)ev_reserve(out, EV_KIND_STARTED, sizeof ask);
}

static void beat_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    answer_ask(payload, out, BEAT_WAKE);
}

static void horn_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    answer_ask(payload, out, HORN_WAKE);
}

static void desk_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    answer_ask(payload, out, 0);
}

static void drum_on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick tick;
    (void)view;
    (void)head;
    memcpy(&tick, payload, sizeof tick);
    if (kit_drum_refuses) (void)ev_reserve(out, EV_KIND_STARTED, sizeof tick);
    if (kit_drum_every_s != 0) emit_wake(out, DRUM_WAKE, kit_drum_every_s, tick.at_s);
}

static const ev_emit beat_emits[] = {{.kind = BEAT_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit drum_emits[] = {{.kind = DRUM_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit horn_emits[] = {{.kind = HORN_WAKE, .most = 1, .entry = &clock_wake_entry}};

static const ev_handler beat_handlers[] = {{.kind = BEAT_ASK, .least = sizeof(kit_ask), .entry = &beat_ask_entry,
                                           .handle = beat_on_ask, .emits = beat_emits, .emit_count = 1}};
static const ev_handler drum_handlers[] = {{.kind = DRUM_TICK, .least = CLOCK_TICK_BYTES, .entry = &clock_tick_entry,
                                           .handle = drum_on_tick, .emits = drum_emits, .emit_count = 1}};
static const ev_handler horn_handlers[] = {{.kind = HORN_ASK, .least = sizeof(kit_ask), .entry = &horn_ask_entry,
                                           .handle = horn_on_ask, .emits = horn_emits, .emit_count = 1}};
static const ev_handler desk_handlers[] = {
    {.kind = DESK_ASK, .least = sizeof(kit_ask), .entry = &desk_ask_entry, .handle = desk_on_ask}};

static const ev_fold beat_folds[] = {
    {.kind = BEAT_TICK, .least = CLOCK_TICK_BYTES, .entry = &clock_tick_entry, .fold = tally_fold},
    {.kind = BEAT_WAKE, .least = CLOCK_WAKE_BYTES, .entry = &clock_wake_entry, .fold = tally_fold},
    {.kind = BEAT_ASK, .least = sizeof(kit_ask), .entry = &beat_ask_entry, .fold = tally_fold},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = tally_fold},
};
static const ev_fold drum_folds[] = {
    {.kind = DRUM_TICK, .least = CLOCK_TICK_BYTES, .entry = &clock_tick_entry, .fold = tally_fold},
    {.kind = DRUM_WAKE, .least = CLOCK_WAKE_BYTES, .entry = &clock_wake_entry, .fold = tally_fold},
};
static const ev_fold horn_folds[] = {
    {.kind = HORN_TICK, .least = CLOCK_TICK_BYTES, .entry = &clock_tick_entry, .fold = tally_fold},
    {.kind = HORN_WAKE, .least = CLOCK_WAKE_BYTES, .entry = &clock_wake_entry, .fold = tally_fold},
    {.kind = HORN_ASK, .least = sizeof(kit_ask), .entry = &horn_ask_entry, .fold = tally_fold},
};
static const ev_fold desk_folds[] = {
    {.kind = DESK_ASK, .least = sizeof(kit_ask), .entry = &desk_ask_entry, .fold = desk_fold},
};

static const ev_selector beat_selectors[] = {
    {.name = "beat.tally", .offset = 0, .bytes = sizeof(kit_tally), .folds = beat_folds, .fold_count = 4}};
static const ev_selector drum_selectors[] = {
    {.name = "drum.tally", .offset = 0, .bytes = sizeof(kit_tally), .folds = drum_folds, .fold_count = 2}};
static const ev_selector horn_selectors[] = {
    {.name = "horn.tally", .offset = 0, .bytes = sizeof(kit_tally), .folds = horn_folds, .fold_count = 3}};
static const ev_selector desk_selectors[] = {
    {.name = "desk.tally", .offset = 0, .bytes = sizeof(kit_tally), .folds = desk_folds, .fold_count = 1}};

static const ev_module beat_module = {.name = "beat.keeper", .handlers = beat_handlers, .handler_count = 1,
                                      .selectors = beat_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(kit_tally)};
static const ev_module drum_module = {.name = "drum.keeper", .handlers = drum_handlers, .handler_count = 1,
                                      .selectors = drum_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(kit_tally)};
static const ev_module horn_module = {.name = "horn.keeper", .handlers = horn_handlers, .handler_count = 1,
                                      .selectors = horn_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(kit_tally)};
static const ev_module desk_module = {.name = "desk.keeper", .handlers = desk_handlers, .handler_count = 1,
                                      .selectors = desk_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(kit_tally)};

static const ev_instance beat_instances[] = {
    {.module = &beat_module, .state = &kit_tallies[BEAT], .state_bytes = sizeof(kit_tally)}};
static const ev_instance drum_instances[] = {
    {.module = &drum_module, .state = &kit_tallies[DRUM], .state_bytes = sizeof(kit_tally)}};
static const ev_instance horn_instances[] = {
    {.module = &horn_module, .state = &kit_tallies[HORN], .state_bytes = sizeof(kit_tally)}};
static const ev_instance desk_instances[] = {
    {.module = &desk_module, .state = &kit_desk, .state_bytes = sizeof(kit_tally)}};

static const ev_subsystem band_subsystems[] = {
    {.name = "beat", .catalog = &beat_catalog, .instances = beat_instances, .instance_count = 1},
    {.name = "drum", .catalog = &drum_catalog, .instances = drum_instances, .instance_count = 1},
};
static const ev_subsystem solo_subsystems[] = {
    {.name = "horn", .catalog = &horn_catalog, .instances = horn_instances, .instance_count = 1}};
static const ev_subsystem calm_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = desk_instances, .instance_count = 1}};

static const ev_kind_ref band_inputs[] = {{.kind = BEAT_TICK, .entry = &clock_tick_entry},
                                          {.kind = BEAT_ASK, .entry = &beat_ask_entry},
                                          {.kind = DRUM_TICK, .entry = &clock_tick_entry}};
static const ev_kind_ref band_outlets[] = {{.kind = BEAT_WAKE, .entry = &clock_wake_entry},
                                           {.kind = DRUM_WAKE, .entry = &clock_wake_entry}};
static const ev_kind_ref solo_inputs[] = {{.kind = HORN_TICK, .entry = &clock_tick_entry},
                                          {.kind = HORN_ASK, .entry = &horn_ask_entry}};
static const ev_kind_ref solo_outlets[] = {{.kind = HORN_WAKE, .entry = &clock_wake_entry}};
static const ev_kind_ref calm_inputs[] = {{.kind = DESK_ASK, .entry = &desk_ask_entry}};

static const ev_system band_system = {
    .name = "band", .subsystems = band_subsystems, .subsystem_count = 2, .inputs = band_inputs, .input_count = 3,
    .outlets = band_outlets, .outlet_count = 2, .step_bytes = KIT_STEP_BYTES, .inbox_bytes = KIT_INBOX_BYTES,
    .inbox_inputs = KIT_INBOX_INPUTS};
static const ev_system solo_system = {
    .name = "solo", .subsystems = solo_subsystems, .subsystem_count = 1, .inputs = solo_inputs, .input_count = 2,
    .outlets = solo_outlets, .outlet_count = 1, .step_bytes = KIT_STEP_BYTES, .inbox_bytes = SOLO_INBOX_BYTES,
    .inbox_inputs = SOLO_INBOX_INPUTS};
static const ev_system calm_system = {
    .name = "calm", .subsystems = calm_subsystems, .subsystem_count = 1, .inputs = calm_inputs, .input_count = 1,
    .step_bytes = KIT_STEP_BYTES, .inbox_bytes = KIT_INBOX_BYTES, .inbox_inputs = KIT_INBOX_INPUTS};

static const ev_system *const kit_systems[] = {&band_system, &solo_system, &calm_system};

const ev_application clock_kit_application = {.name = "clock", .systems = kit_systems, .system_count = KIT_SYSTEMS};

void kit_reset_states(void) {
    memset(kit_tallies, 0, sizeof kit_tallies);
    memset(&kit_desk, 0, sizeof kit_desk);
}

void kit_reset_log(void) {
    kit_tick_count = 0;
    kit_drum_every_s = 0;
    kit_drum_refuses = false;
    memset(newest_seq, 0, sizeof newest_seq);
}
