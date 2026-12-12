#include "tools/parity/settle/settle.h"

#include <string.h>

#include "lib/base/core/parse.h"

enum { SECONDS_DIGITS = 10, MILLIS_DIGITS = 13, MICROS_DIGITS = 16, MILLIS = 1000, MICROS = 1000000 };

typedef struct explain_state {
    const settle_table *table;
    settle_step *match;
    bool moved;
} explain_state;

typedef struct cursor {
    core_str_t text;
    size_t at;
} cursor;

static bool is_digit(char letter) {
    return letter >= '0' && letter <= '9';
}

static core_str_t take_run(cursor *walk, bool digits) {
    size_t begin = walk->at;
    while (walk->at < walk->text.len && is_digit(walk->text.ptr[walk->at]) == digits) walk->at++;
    return (core_str_t){walk->text.ptr + begin, walk->at - begin};
}

static uint64_t unit_of(size_t digits) {
    if (digits == SECONDS_DIGITS) return 1u;
    if (digits == MILLIS_DIGITS) return MILLIS;
    return digits == MICROS_DIGITS ? MICROS : 0u;
}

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

static bool moved_stamp(const settle_table *table, core_str_t old_run, core_str_t new_run, settle_step *match) {
    uint64_t unit = unit_of(old_run.len);
    uint64_t old_value = 0;
    uint64_t new_value = 0;
    uint64_t window = 0;
    if (unit == 0 || new_run.len != old_run.len || !core_parse_u64(old_run, &old_value)) return false;
    if (!core_parse_u64(new_run, &new_value) || new_value <= old_value || (new_value - old_value) % unit != 0) return false;
    if (!window_of(table, old_value / unit, &window)) return false;
    return step_with_shift(table, window, (new_value - old_value) / unit, match);
}

static bool runs_agree(explain_state *state, core_str_t old_run, core_str_t new_run) {
    if (core_str_eq(old_run, new_run)) return true;
    if (!moved_stamp(state->table, old_run, new_run, state->match)) return false;
    state->moved = true;
    return true;
}

bool settle_explain(const settle_table *table, core_str_t old_line, core_str_t new_line, settle_step *match) {
    cursor old_walk = {old_line, 0};
    cursor new_walk = {new_line, 0};
    explain_state state = {table, match, false};
    if (table == NULL || match == NULL) return false;
    for (;;) {
        if (!core_str_eq(take_run(&old_walk, false), take_run(&new_walk, false))) return false;
        if (old_walk.at >= old_line.len || new_walk.at >= new_line.len) break;
        if (!runs_agree(&state, take_run(&old_walk, true), take_run(&new_walk, true))) return false;
    }
    return state.moved && old_walk.at >= old_line.len && new_walk.at >= new_line.len;
}
