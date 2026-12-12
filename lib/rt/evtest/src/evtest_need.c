#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

enum { MODE_OTHER = 0, MODE_TICK, MODE_START, MODE_CROSS, TICK_AT_OFFSET = 4 };

typedef struct need_judge {
    evtest_need need;
    evtest_need_before before;
    evtest_scan scan;
    uint32_t mode;
    uint32_t at_s;
    uint32_t posters;
} need_judge;

static bool time_known(const evtest_event *event) {
    return event->time_us != INT64_MIN;
}

static bool crosses(const evtest *bench, uint16_t kind) {
    for (uint16_t index = 0; index < bench->need.cross_count; index++) {
        if (bench->need.cross_kinds[index] == kind) return true;
    }
    return false;
}

static uint32_t mode_of(const evtest *bench, const evtest_event *event) {
    if (event->kind == EV_KIND_STARTED) return MODE_START;
    if (crosses(bench, event->kind)) return MODE_CROSS;
    return event->kind == bench->need.tick_kind ? MODE_TICK : MODE_OTHER;
}

static uint32_t tick_at(const evtest_event *event) {
    uint32_t at_s = 0;
    if (event->payload == NULL || event->len < TICK_AT_OFFSET + sizeof at_s) return 0;
    memcpy(&at_s, (const unsigned char *)event->payload + TICK_AT_OFFSET, sizeof at_s);
    return at_s;
}

static evtest_need needed(const evtest *bench, const evtest_event *event) {
    return bench->need.need(bench, bench->need.context, time_known(event));
}

void evtest_need_begin(evtest_kit *kit, const evtest_event *event, evtest_need_before *before) {
    evtest_need need = needed(&kit->bench, event);
    kit->bench.memory.fault = EVTEST_NEED_OK;
    before->need_s = need.seconds;
    before->data_time = need.data_time;
    before->pending = evtest_need_pending(&kit->bench);
    before->hash = evtest_need_hash(&kit->bench);
}

static bool wanted(const need_judge *judge) {
    if (judge->need.seconds == 0) return false;
    if (judge->mode != MODE_OTHER) return true;
    return judge->before.pending == 0 || judge->need.seconds < judge->before.pending;
}

static uint32_t expected_after(const need_judge *judge) {
    if (judge->mode == MODE_OTHER && !judge->need.data_time) return 1;
    return judge->need.seconds;
}

static evtest_need_fault cross_fault(const need_judge *judge) {
    if (judge->before.pending == 1) return judge->scan.wakes > 0 ? EVTEST_NEED_WAKE_UNWANTED : EVTEST_NEED_OK;
    if (judge->scan.wakes == 0) return EVTEST_NEED_WAKE_MISSING;
    if (judge->scan.wakes > judge->posters) return EVTEST_NEED_WAKE_TWICE;
    if (judge->scan.least.after_s != 1) return EVTEST_NEED_WAKE_AFTER;
    return judge->scan.least.from_s == 0 ? EVTEST_NEED_OK : EVTEST_NEED_WAKE_FROM;
}

static bool soon_enough(const need_judge *judge, evtest_wake_record wake, uint32_t after_s, uint32_t from_s) {
    if (wake.after_s > after_s) return false;
    return wake.from_s == from_s || (judge->mode == MODE_TICK && wake.from_s == 0u);
}

static bool posted(const need_judge *judge, uint32_t after_s, uint32_t from_s) {
    return judge->scan.wakes > 0 && soon_enough(judge, judge->scan.least, after_s, from_s);
}

static evtest_need_fault shared_fault(const need_judge *judge) {
    uint32_t from = judge->mode == MODE_TICK ? judge->at_s : 0;
    uint32_t after = judge->mode == MODE_CROSS ? 1u : expected_after(judge);
    bool owed = judge->mode == MODE_CROSS ? judge->before.pending != 1 : wanted(judge);
    if (!owed) return EVTEST_NEED_OK;
    if (judge->scan.wakes == 0) return EVTEST_NEED_WAKE_MISSING;
    return posted(judge, after, from) ? EVTEST_NEED_OK : EVTEST_NEED_WAKE_AFTER;
}

static evtest_need_fault wake_fault(const need_judge *judge) {
    uint32_t from = judge->mode == MODE_TICK ? judge->at_s : 0;
    if (judge->posters > 1) return shared_fault(judge);
    if (judge->mode == MODE_CROSS) return cross_fault(judge);
    if (!wanted(judge)) return judge->scan.wakes > 0 ? EVTEST_NEED_WAKE_UNWANTED : EVTEST_NEED_OK;
    if (judge->scan.wakes == 0) return EVTEST_NEED_WAKE_MISSING;
    if (judge->scan.wakes > judge->posters) return EVTEST_NEED_WAKE_TWICE;
    if (judge->scan.least.after_s != expected_after(judge)) return EVTEST_NEED_WAKE_AFTER;
    return judge->scan.least.from_s == from ? EVTEST_NEED_OK : EVTEST_NEED_WAKE_FROM;
}

static evtest_need_fault pending_fault(const need_judge *judge, uint32_t pending) {
    if (judge->need.seconds == 0) return EVTEST_NEED_OK;
    if (pending == 0) return EVTEST_NEED_NO_WAKE_BEHIND;
    return pending > judge->need.seconds ? EVTEST_NEED_WAKE_TOO_LATE : EVTEST_NEED_OK;
}

static evtest_need_fault idle_fault(const need_judge *judge, uint64_t hash) {
    bool idle = judge->mode == MODE_TICK && judge->before.need_s == 1 && !judge->before.data_time &&
                judge->scan.visible == 0 && judge->posters == 1;
    return idle && hash == judge->before.hash ? EVTEST_NEED_TICK_IDLE : EVTEST_NEED_OK;
}

static evtest_need_fault judged(const evtest *bench, const need_judge *judge) {
    evtest_need_fault fault = wake_fault(judge);
    if (fault == EVTEST_NEED_OK) fault = pending_fault(judge, evtest_need_pending(bench));
    return fault == EVTEST_NEED_OK ? idle_fault(judge, evtest_need_hash(bench)) : fault;
}

static bool excuse_holds(evtest_need_memory *memory, uint64_t hash, uint32_t mode) {
    if ((mode != MODE_OTHER && mode != MODE_CROSS) || memory->snapshot != hash) memory->excused = false;
    return memory->excused;
}

evtest_rc evtest_need_end(evtest_kit *kit, const evtest_event *event, const evtest_need_before *before, evtest_rc ran) {
    evtest_need_memory *memory = &kit->bench.memory;
    uint64_t hash = evtest_need_hash(&kit->bench);
    need_judge judge = {.before = *before, .mode = mode_of(&kit->bench, event), .at_s = tick_at(event),
                        .posters = kit->bench.need.posters > 1 ? kit->bench.need.posters : 1u};
    if (kit->spoiled) return ran;
    if (ran == EVTEST_REFUSED) {
        *memory = (evtest_need_memory){.snapshot = hash, .fault = EVTEST_NEED_OK, .excused = true};
        return ran;
    }
    if (excuse_holds(memory, hash, judge.mode)) return ran;
    judge.need = needed(&kit->bench, event);
    if (!evtest_scan_outputs(&kit->bench, &judge.scan)) return ran;
    memory->fault = judged(&kit->bench, &judge);
    return memory->fault == EVTEST_NEED_OK ? ran : EVTEST_NEED;
}

bool evtest_need_open(evtest_kit *kit, const evtest_need_config *config) {
    evtest *bench = &kit->bench;
    if (config == NULL) return true;
    bench->need = *config;
    bench->memory = (evtest_need_memory){0};
    if (config->need == NULL || config->tick_kind == config->wake_kind) return false;
    if (config->cross_count > 0 && config->cross_kinds == NULL) return false;
    if (config->posters > EVTEST_POSTERS_MAX) return false;
    if (evtest_entry_of(bench, config->tick_kind) == NULL || evtest_entry_of(bench, config->wake_kind) == NULL) {
        return false;
    }
    return evtest_need_located(bench);
}

evtest_need_fault evtest_kit_need_fault(const evtest_kit *kit) {
    return kit == NULL ? EVTEST_NEED_OK : kit->bench.memory.fault;
}
