#include "tools/parity/cases/calendar/calcase_coverage.h"

#include <stdint.h>
#include <string.h>

#include "tools/parity/cases/calendar/calcase_bundle.h"
#include "tools/parity/cases/calendar/calcase_cases.h"
#include "tools/parity/cases/calendar/calcase_goldens.h"

typedef struct scan_state {
    calcase_coverage *result;
    core_str_t names;
    core_str_t transcript;
    size_t step;
    size_t first_step;
    size_t block;
    bool block_bad;
    bool block_has_expectation;
} scan_state;

typedef struct resume_point {
    size_t text_at;
    size_t needle_at;
} resume_point;

static char case_room[CALCASE_CASE_TEXT_BYTES];

static bool digit_at(core_str_t text, size_t index) {
    return index < text.len && text.ptr[index] >= '0' && text.ptr[index] <= '9';
}

static bool step_literal(core_str_t text, core_str_t needle, size_t *text_at, size_t *needle_at) {
    if (needle.ptr[*needle_at] == '#') {
        if (!digit_at(text, *text_at)) return false;
        while (digit_at(text, *text_at)) (*text_at)++;
    } else if (*text_at >= text.len || text.ptr[*text_at] != needle.ptr[*needle_at]) {
        return false;
    } else {
        (*text_at)++;
    }
    (*needle_at)++;
    return true;
}

static bool step_wild(core_str_t text, size_t *text_at) {
    if (*text_at >= text.len || text.ptr[*text_at] == '\\') return false;
    *text_at += 1u;
    return true;
}

static bool matches_at(core_str_t text, size_t start, core_str_t needle) {
    size_t text_at = start;
    size_t needle_at = 0;
    resume_point star = {0, SIZE_MAX};
    while (needle_at < needle.len) {
        if (needle.ptr[needle_at] == '~') {
            star.needle_at = ++needle_at;
            if (!step_wild(text, &text_at)) return false;
            star.text_at = text_at;
        } else if (!step_literal(text, needle, &text_at, &needle_at)) {
            if (star.needle_at == SIZE_MAX || star.text_at >= text.len || text.ptr[star.text_at] == '\\') return false;
            text_at = ++star.text_at;
            needle_at = star.needle_at;
        }
    }
    return true;
}

bool calcase_coverage_has(core_str_t text, core_str_t needle) {
    for (size_t start = 0; start <= text.len; start++) {
        if (matches_at(text, start, needle)) return true;
    }
    return false;
}

core_str_t calcase_coverage_name(core_str_t names, size_t index) {
    core_str_t line = calcase_line_of(names, index + 1);
    size_t space = core_str_find(line, core_str_from_cstr(" "));
    return space == CORE_NPOS ? line : (core_str_t){line.ptr, space};
}

static size_t name_index(core_str_t names, core_str_t word) {
    size_t count = 0;
    while (calcase_line_of(names, count + 1).len > 0) {
        if (core_str_eq(calcase_coverage_name(names, count), word)) return count;
        count++;
    }
    return SIZE_MAX;
}

static unsigned char claim_of(core_str_t names, size_t index) {
    core_str_t line = calcase_line_of(names, index + 1);
    if (core_str_find(line, core_str_from_cstr(" module")) != CORE_NPOS) return CALCASE_BY_MODULE;
    if (core_str_find(line, core_str_from_cstr(" case")) != CORE_NPOS) return CALCASE_BY_CASE;
    return core_str_find(line, core_str_from_cstr(" unreachable")) != CORE_NPOS ? CALCASE_BY_NOTE : CALCASE_BY_NOTHING;
}

static bool is_marker(core_str_t line, core_str_t *word, core_str_t *note) {
    core_str_t rest;
    if (!core_str_starts_with(line, core_str_from_cstr("# caltool_"))) return false;
    rest = (core_str_t){line.ptr + 2u, line.len - 2u};
    if (!core_str_split_once(rest, core_str_from_cstr(" "), word, note)) {
        *word = rest;
        *note = (core_str_t){rest.ptr + rest.len, 0};
    }
    return core_str_find(*word, core_str_from_cstr("/")) != CORE_NPOS;
}

static void close_block(scan_state *state) {
    if (state->block != SIZE_MAX && state->block_has_expectation && !state->block_bad && state->result->settled[state->block] == 0) {
        state->result->settled[state->block] = CALCASE_BY_CASE;
    }
}

static void start_block(scan_state *state, core_str_t word, core_str_t note) {
    close_block(state);
    state->result->blocks++;
    state->block = name_index(state->names, word);
    state->block_bad = false;
    state->block_has_expectation = false;
    state->first_step = state->step + 1;
    if (state->block == SIZE_MAX) {
        state->result->unknown_names++;
    } else if (core_str_starts_with(note, core_str_from_cstr("unreachable"))) {
        state->result->settled[state->block] = CALCASE_BY_NOTE;
    }
}

static bool seen_in_block(const scan_state *state, core_str_t needle) {
    for (size_t step = state->first_step; step <= state->step; step++) {
        if (calcase_coverage_has(calcase_line_of(state->transcript, step + 1), needle)) return true;
    }
    return false;
}

static void take_expectation(scan_state *state, core_str_t needle) {
    state->result->expectations++;
    state->block_has_expectation = true;
    if (state->block == SIZE_MAX || !seen_in_block(state, needle)) {
        state->result->missed_expectations++;
        state->block_bad = true;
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

static bool load_case(const calcase_case_def *def, core_str_t *text, core_str_t *transcript) {
    core_buf_t room;
    core_str_t bundle;
    core_str_t case_id;
    calcase_block block;
    if (!core_buf_init(&room, case_room, sizeof case_room) || !calcase_case_text(def, &room)) return false;
    *text = core_buf_str(&room);
    if (!calcase_case_id(*text, &case_id) || !calcase_golden_of(def->group, &bundle) || !calcase_bundle_find(bundle, case_id, &block)) return false;
    *transcript = block.transcript;
    return true;
}

static bool scan_case(calcase_coverage *result, core_str_t names, const calcase_case_def *def) {
    scan_state state = {result, names, {NULL, 0}, 0, 0, SIZE_MAX, false, false};
    core_str_t text;
    core_str_t line;
    core_str_t tail;
    if (!load_case(def, &text, &state.transcript)) return false;
    while (text.len > 0 && core_str_split_once(text, core_str_from_cstr("\n"), &line, &tail)) {
        take_line(&state, line);
        text = tail;
    }
    close_block(&state);
    result->cases++;
    return true;
}

static void judge_claims(calcase_coverage *result, core_str_t names) {
    for (size_t index = 0; index < result->names; index++) {
        result->claimed[index] = claim_of(names, index);
        if (result->claimed[index] == CALCASE_BY_MODULE) {
            result->settled[index] = CALCASE_BY_MODULE;
        } else if (result->claimed[index] != result->settled[index]) {
            result->wrong_claims++;
        }
    }
}

bool calcase_coverage_scan(calcase_coverage *result, core_str_t names) {
    memset(result, 0, sizeof *result);
    while (calcase_line_of(names, result->names + 1).len > 0) {
        result->names++;
    }
    if (result->names > CALCASE_COVERAGE_NAMES) return false;
    for (size_t index = 0; index < calcase_case_count; index++) {
        if (calcase_cases[index].origin == CALCASE_FROM_FILE && !scan_case(result, names, &calcase_cases[index])) return false;
    }
    judge_claims(result, names);
    return true;
}
