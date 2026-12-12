#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/tests/need.h"

static _Alignas(8) unsigned char need_area[NEED_AREA_BYTES];
static _Alignas(8) unsigned char need_scratch[NEED_SCRATCH_BYTES];
static _Alignas(8) unsigned char need_journal[NEED_JOURNAL_BYTES];
static ev_instance need_instances[1];
static ev_subsystem need_subsystem;

static evtest_need need_hook(const evtest *bench, void *context, bool time_known) {
    uint32_t bytes = 0;
    const need_state *state = evtest_state(bench, "need.state", &bytes);
    (void)context;
    if (state == NULL || bytes != sizeof *state) return (evtest_need){0};
    return need_of(state, time_known);
}

const evtest_need_config need_config = {.need = need_hook, .context = NULL, .wake_selector = "need.state",
                                        .wake_offset = offsetof(need_state, wake_s), .tick_kind = NEED_TICK,
                                        .wake_kind = NEED_WAKE};

const evtest_need_config need_two_config = {.need = need_hook, .context = NULL, .wake_selector = "need.state",
                                            .wake_offset = offsetof(need_state, wake_s), .tick_kind = NEED_TICK,
                                            .wake_kind = NEED_WAKE, .posters = 2};

static const uint16_t need_cross_kinds[] = {NEED_SEEN};

const evtest_need_config need_cross_config = {.need = need_hook, .context = NULL, .wake_selector = "need.state",
                                              .wake_offset = offsetof(need_state, wake_s), .tick_kind = NEED_TICK,
                                              .wake_kind = NEED_WAKE, .cross_kinds = need_cross_kinds,
                                              .cross_count = 1};

bool need_open_with(evtest_kit *kit, const evtest_need_config *config) {
    evtest_config bench = {.system_name = "need", .subsystem = &need_subsystem, .module = "need.module",
                           .area = need_area, .area_bytes = sizeof need_area, .scratch = need_scratch,
                           .scratch_bytes = sizeof need_scratch};
    evtest_kit_config extra = {.journal = need_journal, .journal_bytes = sizeof need_journal,
                               .step_bytes = NEED_STEP_BYTES, .inputs = need_inputs,
                               .input_count = need_input_count, .need = config};
    evwire_report report;
    memset(need_states, 0, sizeof need_states);
    need_instances[0] = (ev_instance){.module = &need_module, .state = &need_states[0],
                                      .state_bytes = sizeof need_states[0]};
    need_subsystem = (ev_subsystem){.name = "need", .catalog = &need_catalog, .instances = need_instances,
                                    .instance_count = 1};
    need_mode = NEED_MODE_RIGHT;
    return evtest_kit_open(kit, &bench, &extra, &report) == EVTEST_OK;
}

bool need_open(evtest_kit *kit) {
    return need_open_with(kit, &need_config);
}

bool need_open_plain(evtest_kit *kit) {
    return need_open_with(kit, NULL);
}

evtest_rc need_step_set(evtest_kit *kit, const need_set *order, int64_t time_us) {
    evtest_event event = {.kind = NEED_SET, .len = sizeof *order, .payload = order, .time_us = time_us,
                          .stored = false};
    return evtest_kit_step(kit, &event);
}

evtest_rc need_step_tick(evtest_kit *kit, uint32_t missed, uint32_t at_s) {
    clock_tick tick = {.missed = missed, .at_s = at_s, .asked_s = at_s, .reserved = 0};
    evtest_event event = {.kind = NEED_TICK, .len = sizeof tick, .payload = &tick, .time_us = NEED_TIME,
                          .stored = false};
    return evtest_kit_step(kit, &event);
}

evtest_rc need_step_start(evtest_kit *kit, uint64_t starts, int64_t time_us) {
    return evtest_kit_start(kit, starts, time_us);
}

evtest_rc need_step_due(evtest_kit *kit, uint32_t due_s, uint32_t owed) {
    need_set order = {.due_s = due_s, .owed = owed, .data_time = 0, .refuse = 0};
    return need_step_set(kit, &order, NEED_TIME);
}

evtest_rc need_step_refused(evtest_kit *kit, uint32_t due_s) {
    need_set order = {.due_s = due_s, .owed = 0, .data_time = 0, .refuse = 1};
    return need_step_set(kit, &order, NEED_TIME);
}

evtest_rc need_step_seen(evtest_kit *kit) {
    need_work seen = {.count = 1, .reserved = 0};
    evtest_event event = {.kind = NEED_SEEN, .len = sizeof seen, .payload = &seen, .time_us = NEED_TIME,
                          .stored = false};
    return evtest_kit_step(kit, &event);
}

const need_state *need_state_of(const evtest_kit *kit) {
    uint32_t bytes = 0;
    const need_state *state = evtest_state(&kit->bench, "need.state", &bytes);
    return bytes == sizeof *state ? state : NULL;
}

void need_preset(evtest_kit *kit, const need_state *state) {
    evtest_kit_preset(kit, "need.state", state, sizeof *state);
}
