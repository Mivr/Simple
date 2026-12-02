#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/chain.h"

enum { CHAIN_PARTS = 6 };

static _Alignas(8) unsigned char chain_area[CHAIN_AREA_BYTES];
static _Alignas(8) unsigned char chain_scratch[CHAIN_SCRATCH_BYTES];
static _Alignas(8) unsigned char chain_journal[CHAIN_JOURNAL_BYTES];
static ev_instance chain_tables[CHAIN_COPIES][CHAIN_PARTS];
static ev_subsystem chain_subsystems[CHAIN_COPIES];

static ev_instance part_of(uint32_t part, uint32_t copy) {
    static const ev_module *const modules[CHAIN_PARTS] = {&chain_left_module, &chain_right_module,
                                                         &chain_relay_module, &chain_book_module, &chain_eye_module,
                                                         &chain_wake_module};
    ev_instance instance = {.module = modules[part]};
    if (modules[part] != &chain_book_module) return instance;
    instance.state = &chain_books[copy];
    instance.state_bytes = sizeof chain_books[copy];
    return instance;
}

const ev_subsystem *chain_subsystem(uint32_t parts, uint32_t copy) {
    uint16_t count = 0;
    uint32_t place = copy % CHAIN_COPIES;
    for (uint32_t part = 0; part < CHAIN_PARTS; part++) {
        if ((parts & (1u << part)) == 0) continue;
        chain_tables[place][count] = part_of(part, place);
        count++;
    }
    chain_subsystems[place] = (ev_subsystem){.name = "chain", .catalog = &chain_catalog,
                                             .instances = chain_tables[place], .instance_count = count};
    return &chain_subsystems[place];
}

evtest_config chain_config(const char *module, uint32_t parts) {
    evtest_config config = {.system_name = "chain", .subsystem = chain_subsystem(parts, 0), .module = module,
                            .area = chain_area, .area_bytes = sizeof chain_area, .scratch = chain_scratch,
                            .scratch_bytes = sizeof chain_scratch};
    return config;
}

evtest_kit_config chain_extra(void) {
    evtest_kit_config extra = {.journal = chain_journal, .journal_bytes = sizeof chain_journal,
                               .step_bytes = CHAIN_STEP_BYTES, .inputs = chain_inputs,
                               .input_count = chain_input_count, .blobs = NULL, .blob_context = NULL};
    return extra;
}

bool chain_open(evtest_kit *kit, const char *module, uint32_t parts) {
    evtest_config config = chain_config(module, parts);
    evtest_kit_config extra = chain_extra();
    evwire_report report;
    return evtest_kit_open(kit, &config, &extra, &report) == EVTEST_OK;
}

const unsigned char *chain_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    const chain_window *window = context;
    *bytes = 0;
    if (window == NULL || window->blob == NULL) return NULL;
    if (memcmp(hash, chain_named_hash, EV_BLOB_HASH_BYTES) != 0 &&
        memcmp(hash, chain_other_hash, EV_BLOB_HASH_BYTES) != 0) {
        return NULL;
    }
    *bytes = window->blob_bytes;
    return window->blob;
}

evtest_event chain_event(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = CHAIN_TIME, .stored = false};
    return event;
}

evtest_rc chain_step_go(evtest_kit *kit, uint16_t act, uint16_t arg) {
    chain_go order = {.act = act, .arg = arg, .reserved = 0};
    evtest_event event = chain_event(CHAIN_GO, &order, sizeof order);
    return evtest_kit_step(kit, &event);
}

evtest_rc chain_deliver_go(evtest_kit *kit, uint16_t act, uint16_t arg) {
    chain_go order = {.act = act, .arg = arg, .reserved = 0};
    evtest_event event = chain_event(CHAIN_GO, &order, sizeof order);
    return evtest_kit_deliver(kit, &event);
}

evtest_rc chain_fold_hop(evtest_kit *kit, uint16_t kind, uint32_t from, uint32_t depth) {
    chain_hop hop = {.from = from, .depth = depth};
    evtest_event event = chain_event(kind, &hop, sizeof hop);
    return evtest_kit_fold(kit, &event);
}

const chain_log *chain_log_of(const evtest *bench) {
    uint32_t bytes = 0;
    const chain_log *log = evtest_state(bench, "chain.log", &bytes);
    return bytes == sizeof(chain_log) ? log : NULL;
}

const chain_tally *chain_tally_of(const evtest *bench) {
    uint32_t bytes = 0;
    const chain_tally *tally = evtest_state(bench, "chain.tally", &bytes);
    return bytes == sizeof(chain_tally) ? tally : NULL;
}
