#include "tools/parity/settle/settle.h"

#include "lib/base/core/parse.h"
#include "tools/parity/settle/src/settle_internal.h"

enum { SETTLE_MINUTE_SECONDS = 60 };

typedef enum { MINUTE_ABSENT = 0, MINUTE_AGREES = 1, MINUTE_DIFFERS = 2 } minute_verdict;

typedef struct stamp_pair {
    uint64_t unit;
    uint64_t old_value;
    uint64_t new_value;
} stamp_pair;

static bool window_of(const settle_table *table, uint64_t second, uint64_t *window) {
    bool found = false;
    for (uint32_t index = 0; index < table->count; index++) {
        uint64_t start = table->step[index].case_s;
        if (start <= second && (!found || start > *window)) *window = start;
        found = found || start <= second;
    }
    return found;
}

static bool step_with_shift(const settle_table *table, uint64_t window, uint64_t shift, settle_step *match) {
    for (uint32_t index = 0; index < table->count; index++) {
        const settle_step *step = &table->step[index];
        if (step->case_s == window && step->landed_s == window + shift) {
            *match = *step;
            return true;
        }
    }
    return false;
}

static bool stamps_of(core_str_t old_run, core_str_t new_run, stamp_pair *stamps) {
    stamps->unit = settle_unit_of(old_run.len);
    if (stamps->unit == 0 || new_run.len != old_run.len || !core_parse_u64(old_run, &stamps->old_value)) return false;
    return core_parse_u64(new_run, &stamps->new_value);
}

static bool moved_stamp(const settle_table *table, const stamp_pair *stamps, settle_step *match) {
    uint64_t window = 0;
    uint64_t gap;
    if (stamps->new_value <= stamps->old_value) return false;
    gap = stamps->new_value - stamps->old_value;
    if (gap % stamps->unit != 0 || !window_of(table, stamps->old_value / stamps->unit, &window)) return false;
    return step_with_shift(table, window, gap / stamps->unit, match);
}

static bool lead_stamp(const settle_table *table, const stamp_pair *stamps, settle_boot *match) {
    uint64_t gap;
    uint64_t written;
    if (stamps->new_value >= stamps->old_value) return false;
    gap = stamps->old_value - stamps->new_value;
    written = stamps->new_value / stamps->unit;
    if (gap % stamps->unit != 0) return false;
    for (uint32_t index = 0; index < table->boots; index++) {
        const settle_boot *boot = &table->boot[index];
        if (boot->case_s - boot->boot_s == gap / stamps->unit && written >= boot->boot_s && written <= boot->rest_s) {
            *match = *boot;
            return true;
        }
    }
    return false;
}

static int64_t minute_floor(int64_t second) {
    return second - second % SETTLE_MINUTE_SECONDS;
}

static bool boot_minutes(const settle_boot *boot, int64_t zone_s, int64_t old_minute, int64_t new_minute) {
    int64_t shift = (int64_t)(boot->case_s - boot->boot_s);
    for (uint64_t second = boot->boot_s; second <= boot->rest_s; second++) {
        int64_t local = (int64_t)second + zone_s;
        if (minute_floor(local) == new_minute && minute_floor(local + shift) == old_minute) return true;
    }
    return false;
}

static bool minute_lead(const settle_table *table, int64_t old_minute, int64_t new_minute, settle_boot *match) {
    if (!table->zoned) return false;
    for (uint32_t index = 0; index < table->boots; index++) {
        if (boot_minutes(&table->boot[index], table->zone_s, old_minute, new_minute)) {
            *match = table->boot[index];
            return true;
        }
    }
    return false;
}

static minute_verdict minutes_agree(const settle_table *table, settle_why *why, settle_cursor *old_walk, settle_cursor *new_walk) {
    settle_cursor old_probe = *old_walk;
    settle_cursor new_probe = *new_walk;
    int64_t old_minute = 0;
    int64_t new_minute = 0;
    if (!settle_minute(&old_probe, &old_minute) || !settle_minute(&new_probe, &new_minute)) return MINUTE_ABSENT;
    *old_walk = old_probe;
    *new_walk = new_probe;
    if (old_minute == new_minute) return MINUTE_AGREES;
    if (!minute_lead(table, old_minute, new_minute, &why->lead)) return MINUTE_DIFFERS;
    why->booted = true;
    return MINUTE_AGREES;
}

static bool runs_agree(const settle_table *table, settle_why *why, core_str_t old_run, core_str_t new_run) {
    stamp_pair stamps = {0, 0, 0};
    if (core_str_eq(old_run, new_run)) return true;
    if (!stamps_of(old_run, new_run, &stamps)) return false;
    if (moved_stamp(table, &stamps, &why->moved)) {
        why->forward = true;
        return true;
    }
    if (!lead_stamp(table, &stamps, &why->lead)) return false;
    why->booted = true;
    return true;
}

static bool digits_agree(const settle_table *table, settle_why *why, settle_cursor *old_walk, settle_cursor *new_walk) {
    minute_verdict verdict = minutes_agree(table, why, old_walk, new_walk);
    if (verdict != MINUTE_ABSENT) return verdict == MINUTE_AGREES;
    return runs_agree(table, why, settle_take_run(old_walk, true), settle_take_run(new_walk, true));
}

static bool lines_agree(const settle_table *table, settle_why *why, core_str_t old_line, core_str_t new_line) {
    settle_cursor old_walk = {old_line, 0};
    settle_cursor new_walk = {new_line, 0};
    for (;;) {
        if (!core_str_eq(settle_take_run(&old_walk, false), settle_take_run(&new_walk, false))) return false;
        if (old_walk.index >= old_line.len || new_walk.index >= new_line.len) break;
        if (!digits_agree(table, why, &old_walk, &new_walk)) return false;
    }
    return old_walk.index >= old_line.len && new_walk.index >= new_line.len;
}

bool settle_explain(const settle_table *table, core_str_t old_line, core_str_t new_line, settle_why *why) {
    if (table == NULL || why == NULL) return false;
    *why = (settle_why){{0, 0}, {0, 0, 0}, false, false};
    return lines_agree(table, why, old_line, new_line) && (why->forward || why->booted);
}
