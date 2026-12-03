#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/large_fixture.h"

enum { LARGE_AREA_BYTES = 4096, LARGE_SCRATCH_BYTES = 64, LARGE_SCRAMBLE = 0x5A };

static _Alignas(8) unsigned char large_area[LARGE_AREA_BYTES];
static _Alignas(8) unsigned char large_scratch[LARGE_SCRATCH_BYTES];

_Alignas(8) large_table large_state;

static const ev_field go_fields[] = {
    {.name = "act", .scalar = EV_U32, .offset = offsetof(large_go, act), .count = 1, .bounded = true, .low = 0,
     .high = LARGE_ACT_HIGH},
    {.name = "position", .scalar = EV_U32, .offset = offsetof(large_go, position), .count = 1, .bounded = true,
     .low = 0, .high = LARGE_STATE_BYTES - 1},
};

static const ev_field bump_fields[] = {
    {.name = "position", .scalar = EV_U32, .offset = offsetof(large_bump, position), .count = 1, .bounded = true,
     .low = 0, .high = LARGE_STATE_BYTES - 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(large_bump, reserved),
     .count = 1},
};

const ev_entry large_go_entry = {.name = "large.go", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                 .fixed_bytes = sizeof(large_go), .fields = go_fields, .field_count = 2};

const ev_entry large_bump_entry = {.name = "large.bump", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(large_bump), .fields = bump_fields, .field_count = 2};

static const ev_entry *const large_entries[] = {&large_go_entry, &large_bump_entry};

const ev_catalog large_catalog = {.name = "fixture.large", .scope = 1, .entries = large_entries, .entry_count = 2};

static void large_on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    large_go order;
    large_bump bump = {.position = 0, .reserved = 0};
    unsigned char *place;
    memcpy(&order, payload, sizeof order);
    (void)view;
    (void)head;
    if (order.position >= LARGE_STATE_BYTES) return;
    if (order.act == LARGE_ACT_WRITE_STATE) {
        large_state.bytes[order.position] ^= LARGE_SCRAMBLE;
        return;
    }
    bump.position = order.position;
    place = ev_reserve(out, LARGE_BUMP, sizeof bump);
    if (place == NULL) return;
    memcpy(place, &bump, sizeof bump);
    ev_commit(out);
}

static void large_fold_bump_into(void *state, const ev_head *head, const unsigned char *payload) {
    large_table *table = state;
    large_bump bump;
    memcpy(&bump, payload, sizeof bump);
    (void)head;
    if (bump.position < LARGE_STATE_BYTES) table->bytes[bump.position]++;
}

static const ev_emit large_emits[] = {{.kind = LARGE_BUMP, .most = 1, .entry = &large_bump_entry}};

static const ev_handler large_handlers[] = {
    {.kind = LARGE_GO, .least = sizeof(large_go), .entry = &large_go_entry, .handle = large_on_go,
     .emits = large_emits, .emit_count = 1},
};

static const ev_fold large_folds[] = {
    {.kind = LARGE_BUMP, .least = sizeof(large_bump), .entry = &large_bump_entry, .fold = large_fold_bump_into},
};

static const ev_selector large_selectors[] = {
    {.name = "large.table", .offset = 0, .bytes = sizeof(large_table), .folds = large_folds, .fold_count = 1},
};

const ev_module large_module = {.name = "large.holder", .handlers = large_handlers, .handler_count = 1,
                                .selectors = large_selectors, .selector_count = 1,
                                .state_bytes = sizeof(large_table)};

const ev_kind_ref large_inputs[] = {{.kind = LARGE_GO, .entry = &large_go_entry}};

const uint16_t large_input_count = 1;

static const ev_instance large_instances[] = {
    {.module = &large_module, .state = &large_state, .state_bytes = sizeof large_state},
};

static const ev_subsystem large_subsystem = {.name = "large", .catalog = &large_catalog,
                                             .instances = large_instances, .instance_count = 1};

evtest_config large_config(void) {
    evtest_config config = {.system_name = "large", .subsystem = &large_subsystem, .module = "large.holder",
                            .area = large_area, .area_bytes = sizeof large_area, .scratch = large_scratch,
                            .scratch_bytes = sizeof large_scratch};
    return config;
}

evtest_kit_config large_extra(unsigned char *journal, uint32_t journal_bytes) {
    evtest_kit_config extra = {.journal = journal, .journal_bytes = journal_bytes, .step_bytes = LARGE_STEP_BYTES,
                               .inputs = large_inputs, .input_count = large_input_count, .blobs = NULL,
                               .blob_context = NULL};
    return extra;
}

bool large_open(evtest_kit *kit, unsigned char *journal, uint32_t journal_bytes) {
    evtest_config config = large_config();
    evtest_kit_config extra = large_extra(journal, journal_bytes);
    evwire_report report;
    return evtest_kit_open(kit, &config, &extra, &report) == EVTEST_OK;
}

evtest_event large_event(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = LARGE_TIME, .stored = false};
    return event;
}

evtest_rc large_deliver_go(evtest_kit *kit, uint32_t act, uint32_t position) {
    large_go order = {.act = act, .position = position};
    evtest_event event = large_event(LARGE_GO, &order, sizeof order);
    return evtest_kit_deliver(kit, &event);
}

evtest_rc large_step_go(evtest_kit *kit, uint32_t act, uint32_t position) {
    large_go order = {.act = act, .position = position};
    evtest_event event = large_event(LARGE_GO, &order, sizeof order);
    return evtest_kit_step(kit, &event);
}

evtest_rc large_fold_bump(evtest_kit *kit, uint32_t position) {
    large_bump bump = {.position = position, .reserved = 0};
    evtest_event event = large_event(LARGE_BUMP, &bump, sizeof bump);
    return evtest_kit_fold(kit, &event);
}

const large_table *large_table_of(const evtest *bench) {
    uint32_t bytes = 0;
    const large_table *table = evtest_state(bench, "large.table", &bytes);
    return bytes == sizeof(large_table) ? table : NULL;
}
