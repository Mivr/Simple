#include "tools/parity/cases/people/people_coverage.h"

#include <stdint.h>
#include <string.h>

#include "tools/parity/cases/people/people_bundle.h"
#include "tools/parity/cases/people/people_cases.h"
#include "tools/parity/cases/people/people_goldens.h"

typedef struct scan_state {
    people_coverage *result;
    core_str_t names;
    core_str_t transcript;
    size_t step;
    size_t first_step;
    size_t block;
    bool block_bad;
} scan_state;

static bool digit_at(core_str_t text, size_t index) {
    return index < text.len && text.ptr[index] >= '0' && text.ptr[index] <= '9';
}

static bool matches_at(core_str_t text, size_t start, core_str_t needle) {
    size_t at_text = start;
    for (size_t at_needle = 0; at_needle < needle.len; at_needle++) {
        if (needle.ptr[at_needle] == '#') {
            if (!digit_at(text, at_text)) {
                return false;
            }
            while (digit_at(text, at_text)) {
                at_text++;
            }
        } else if (at_text >= text.len || text.ptr[at_text] != needle.ptr[at_needle]) {
            return false;
        } else {
            at_text++;
        }
    }
    return true;
}

bool people_coverage_has(core_str_t text, core_str_t needle) {
    for (size_t start = 0; start <= text.len; start++) {
        if (matches_at(text, start, needle)) {
            return true;
        }
    }
    return false;
}

core_str_t people_coverage_name(core_str_t names, size_t index) {
    return people_line_of(names, index + 1);
}

static size_t name_index(core_str_t names, core_str_t word) {
    size_t count = 0;
    while (people_line_of(names, count + 1).len > 0) {
        if (core_str_eq(people_line_of(names, count + 1), word)) {
            return count;
        }
        count++;
    }
    return SIZE_MAX;
}

static bool is_marker(core_str_t line, core_str_t *word, core_str_t *note) {
    core_str_t prefix = core_str_from_cstr("# ");
    core_str_t rest;
    if (!core_str_starts_with(line, prefix)) {
        return false;
    }
    rest = (core_str_t){line.ptr + prefix.len, line.len - prefix.len};
    if (!core_str_split_once(rest, core_str_from_cstr(" "), word, note)) {
        *word = rest;
        *note = (core_str_t){rest.ptr + rest.len, 0};
    }
    return core_str_find(*word, core_str_from_cstr("/")) != CORE_NPOS && core_str_starts_with(*word, core_str_from_cstr("peopletool_"));
}

static void start_block(scan_state *state, core_str_t word, core_str_t note) {
    state->result->blocks++;
    state->block = name_index(state->names, word);
    state->block_bad = false;
    state->first_step = state->step + 1;
    if (state->block == SIZE_MAX) {
        state->result->unknown_names++;
    } else if (core_str_starts_with(note, core_str_from_cstr("unreachable")) || core_str_starts_with(note, core_str_from_cstr("table"))) {
        state->result->settled[state->block] = 1;
    }
}

static bool seen_in_block(const scan_state *state, core_str_t needle) {
    for (size_t step = state->first_step; step <= state->step; step++) {
        if (people_coverage_has(people_line_of(state->transcript, step + 1), needle)) {
            return true;
        }
    }
    return false;
}

static void take_expectation(scan_state *state, core_str_t needle) {
    state->result->expectations++;
    if (state->block == SIZE_MAX || !seen_in_block(state, needle)) {
        state->result->missed_expectations++;
        state->block_bad = true;
    } else if (!state->block_bad) {
        state->result->settled[state->block] = 1;
    }
}

static bool is_step(core_str_t line) {
    return line.len > 0 && line.ptr[0] != '#' && !core_str_starts_with(line, core_str_from_cstr("case ")) &&
           !core_str_starts_with(line, core_str_from_cstr("at "));
}

static void take_line(scan_state *state, core_str_t line) {
    core_str_t word;
    core_str_t note;
    core_str_t expect = core_str_from_cstr("# expect ");
    if (is_marker(line, &word, &note)) {
        start_block(state, word, note);
    } else if (core_str_starts_with(line, expect)) {
        take_expectation(state, (core_str_t){line.ptr + expect.len, line.len - expect.len});
    } else if (is_step(line)) {
        state->step++;
    }
}

static bool scan_case(people_coverage *result, core_str_t names, const people_case_def *def) {
    scan_state state = {result, names, {NULL, 0}, 0, 0, SIZE_MAX, false};
    core_str_t bundle;
    core_str_t case_id;
    people_block block;
    core_str_t text = {(const char *)def->file, *def->file_length};
    core_str_t line;
    core_str_t tail;
    if (!people_case_id(text, &case_id) || !people_golden_of(def->group, &bundle) || !people_bundle_find(bundle, case_id, &block)) {
        return false;
    }
    state.transcript = block.transcript;
    while (text.len > 0 && core_str_split_once(text, core_str_from_cstr("\n"), &line, &tail)) {
        take_line(&state, line);
        text = tail;
    }
    result->cases++;
    return true;
}

bool people_coverage_scan(people_coverage *result, core_str_t names) {
    memset(result, 0, sizeof *result);
    while (people_line_of(names, result->names + 1).len > 0) {
        result->names++;
    }
    for (size_t index = 0; index < people_case_count; index++) {
        if (people_cases[index].origin == PEOPLE_FROM_FILE && !scan_case(result, names, &people_cases[index])) {
            return false;
        }
    }
    return result->names <= PEOPLE_COVERAGE_NAMES;
}
