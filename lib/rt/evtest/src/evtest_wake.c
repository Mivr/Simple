#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_internal.h"

static bool is_wake(const evtest *bench, const rawfile_record *record) {
    return bench->need.need != NULL && record->head.kind == bench->need.wake_kind;
}

static evtest_wake_record wake_of(const rawfile_record *record) {
    evtest_wake_record wake = {0};
    if (record->head.len >= sizeof wake) memcpy(&wake, record->payload, sizeof wake);
    return wake;
}

bool evtest_scan_outputs(const evtest *bench, evtest_scan *scan) {
    rawfile_record record;
    uint32_t offset = 0;
    *scan = (evtest_scan){0};
    if (!evtest_ready(bench)) return false;
    for (uint32_t index = 0; index < bench->outputs; index++) {
        if (!evtest_next_record(bench->config.area, bench->output_bytes, &offset, &record)) return false;
        if (!is_wake(bench, &record)) {
            scan->visible++;
            continue;
        }
        if (scan->wakes == 0 || wake_of(&record).after_s < scan->least.after_s) scan->least = wake_of(&record);
        if (scan->wakes < EVTEST_SCAN_WAKES) scan->seen[scan->wakes] = wake_of(&record);
        scan->wakes++;
    }
    return true;
}

bool evtest_visible_at(const evtest *bench, uint32_t index, rawfile_record *record) {
    uint32_t offset = 0;
    uint32_t seen = 0;
    if (!evtest_ready(bench)) return false;
    for (uint32_t number = 0; number < bench->outputs; number++) {
        if (!evtest_next_record(bench->config.area, bench->output_bytes, &offset, record)) return false;
        if (is_wake(bench, record)) continue;
        if (seen == index) return true;
        seen++;
    }
    return false;
}

uint32_t evtest_wake_count(const evtest *bench) {
    evtest_scan scan;
    return evtest_scan_outputs(bench, &scan) ? scan.wakes : 0;
}

bool evtest_wake(const evtest *bench, uint32_t index, evtest_wake_record *wake) {
    rawfile_record record;
    uint32_t offset = 0;
    uint32_t seen = 0;
    if (!evtest_ready(bench) || wake == NULL) return false;
    for (uint32_t number = 0; number < bench->outputs; number++) {
        if (!evtest_next_record(bench->config.area, bench->output_bytes, &offset, &record)) return false;
        if (!is_wake(bench, &record)) continue;
        if (seen == index) {
            *wake = wake_of(&record);
            return true;
        }
        seen++;
    }
    return false;
}
