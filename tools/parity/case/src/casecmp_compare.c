#include <string.h>

#include "tools/parity/case/casecmp.h"
#include "tools/parity/case/src/case_internal.h"

typedef struct line_walk {
    core_str_t text;
    size_t position;
} line_walk;

typedef struct side_line {
    bool present;
    core_str_t text;
} side_line;

typedef struct comparison {
    const casecmp_input *input;
    casecmp_accepted *accepted;
    casecmp_counts *counts;
    core_buf_t *report;
    uint32_t skip_line;
    bool strict_dump;
} comparison;

typedef struct line_pair {
    casecmp_place place;
    uint32_t number;
    side_line old_side;
    side_line new_side;
} line_pair;

static side_line next_line(line_walk *walk) {
    const char *feed;
    size_t end;
    if (walk->position >= walk->text.len) {
        return (side_line){false, {NULL, 0}};
    }
    feed = memchr(walk->text.ptr + walk->position, '\n', walk->text.len - walk->position);
    end = feed == NULL ? walk->text.len : (size_t)(feed - walk->text.ptr);
    side_line line = {true, {walk->text.ptr + walk->position, end - walk->position}};
    walk->position = end + 1u;
    return line;
}

static void put_text(const comparison *state, const char *text) {
    core_buf_put_str(state->report, core_str_from_cstr(text));
}

static void put_side(const comparison *state, const char *lead, side_line side) {
    put_text(state, lead);
    if (side.present) {
        put_text(state, ": ");
        core_buf_put_str(state->report, side.text);
    } else {
        put_text(state, " none");
    }
    core_buf_put_char(state->report, '\n');
}

static core_str_t first_word(core_str_t line) {
    const char *space = line.len == 0 ? NULL : memchr(line.ptr, ' ', line.len);
    return space == NULL ? line : (core_str_t){line.ptr, (size_t)(space - line.ptr)};
}

static void put_place(const comparison *state, const line_pair *pair) {
    if (pair->place == CASECMP_AT_STEP) {
        put_text(state, "step ");
        core_buf_put_u64(state->report, pair->number);
        return;
    }
    put_text(state, "dump line ");
    core_buf_put_u64(state->report, pair->number);
    if (pair->old_side.present) {
        put_text(state, " (");
        core_buf_put_str(state->report, first_word(pair->old_side.text));
        put_text(state, ")");
    }
}

static bool step_line_valid(side_line side, uint32_t number) {
    char lead[16];
    core_buf_t prefix;
    core_str_t rest;
    if (!side.present || !core_buf_init(&prefix, lead, sizeof lead)) {
        return false;
    }
    core_buf_put_u64(&prefix, number);
    core_buf_put_char(&prefix, ' ');
    if (!core_str_starts_with(side.text, core_buf_str(&prefix))) {
        return false;
    }
    rest = (core_str_t){side.text.ptr + core_buf_len(&prefix), side.text.len - core_buf_len(&prefix)};
    return rest.len >= 2u && (rest.ptr[0] == '0' || rest.ptr[0] == '1') && rest.ptr[1] == ' ';
}

static bool may_lack(const casecmp_entry *entry) {
    return entry->kind == CASECMP_POLL_EDGE || entry->kind == CASECMP_RESTART_CUT || entry->kind == CASECMP_LEAD;
}

static bool side_matches(const casecmp_entry *entry, core_str_t wanted, side_line side) {
    if (!side.present) {
        return may_lack(entry) && core_str_eq(wanted, core_str_from_cstr("none"));
    }
    return core_str_eq(wanted, side.text);
}

static bool selector_matches(const casecmp_entry *entry, side_line side) {
    return !side.present || core_str_eq(entry->selector, first_word(side.text));
}

static bool entry_matches(const comparison *state, const casecmp_entry *entry, const line_pair *pair) {
    if (entry->kind == CASECMP_UNANSWERED_REPEAT) return false;
    bool same_place = entry->place == (uint32_t)pair->place;
    bool lines = side_matches(entry, entry->old_line, pair->old_side) && side_matches(entry, entry->new_line, pair->new_side);
    if (entry->used != 0 || !same_place || !lines || !core_str_eq(entry->case_id, state->input->case_id)) {
        return false;
    }
    if (pair->place == CASECMP_AT_STEP) {
        return entry->step == pair->number;
    }
    return selector_matches(entry, pair->old_side) && selector_matches(entry, pair->new_side);
}

static casecmp_entry *find_entry(const comparison *state, const line_pair *pair) {
    casecmp_accepted *accepted = state->accepted;
    uint32_t count = accepted->count < CASECMP_ENTRIES ? accepted->count : CASECMP_ENTRIES;
    for (uint32_t index = 0; index < count; index++) {
        if (entry_matches(state, &accepted->entry[index], pair)) {
            return &accepted->entry[index];
        }
    }
    return NULL;
}

static bool pair_well_formed(const line_pair *pair) {
    if (pair->place == CASECMP_AT_DUMP) {
        return pair->old_side.present || pair->new_side.present;
    }
    return step_line_valid(pair->old_side, pair->number) && step_line_valid(pair->new_side, pair->number);
}

static void put_accepted(const comparison *state, const line_pair *pair, casecmp_entry *entry) {
    entry->used = 1;
    state->counts->accepted++;
    put_place(state, pair);
    put_text(state, ": accepted by the entry of accepted line ");
    core_buf_put_u64(state->report, entry->line);
    core_buf_put_char(state->report, '\n');
}

static void put_difference(const comparison *state, const line_pair *pair) {
    state->counts->differing++;
    put_place(state, pair);
    put_text(state, ": differs\n");
    put_side(state, "old", pair->old_side);
    put_side(state, "new", pair->new_side);
}

static void judge(const comparison *state, const line_pair *pair) {
    casecmp_entry *entry;
    if (!pair_well_formed(pair)) {
        put_difference(state, pair);
        return;
    }
    if (pair->old_side.present && pair->new_side.present && core_str_eq(pair->old_side.text, pair->new_side.text)) {
        state->counts->equal++;
        return;
    }
    entry = state->strict_dump && pair->place == CASECMP_AT_DUMP ? NULL : find_entry(state, pair);
    if (entry == NULL) {
        put_difference(state, pair);
        return;
    }
    put_accepted(state, pair, entry);
}

static side_line next_new(const comparison *state, casecmp_place place, line_walk *walk, uint32_t *taken) {
    side_line line = next_line(walk);
    (*taken)++;
    if (place == CASECMP_AT_DUMP && *taken == state->skip_line) {
        line = next_line(walk);
        (*taken)++;
    }
    return line;
}

static void compare_lines(const comparison *state, casecmp_place place, line_walk *old_walk, line_walk *new_walk) {
    line_pair pair = {place, 0, {false, {NULL, 0}}, {false, {NULL, 0}}};
    uint32_t taken = 0;
    for (;;) {
        pair.old_side = next_line(old_walk);
        pair.new_side = next_new(state, place, new_walk, &taken);
        if (!pair.old_side.present && !pair.new_side.present) {
            return;
        }
        pair.number++;
        judge(state, &pair);
    }
}

static void check_end(const comparison *state, core_str_t text, const char *name) {
    if (text.len > 0 && text.ptr[text.len - 1u] != '\n') {
        state->counts->differing++;
        put_text(state, "the ");
        put_text(state, name);
        put_text(state, " does not end with a line feed\n");
    }
}

static void check_head(const comparison *state, line_walk *walk, const char *name) {
    side_line head = next_line(walk);
    core_str_t lead = core_str_from_cstr("case ");
    core_str_t case_id = state->input->case_id;
    bool named = head.present && head.text.len == lead.len + case_id.len && core_str_starts_with(head.text, lead) &&
                 core_str_eq((core_str_t){head.text.ptr + lead.len, case_id.len}, case_id);
    if (!named) {
        state->counts->differing++;
        put_text(state, "the ");
        put_text(state, name);
        put_text(state, " is not a transcript of case ");
        core_buf_put_str(state->report, case_id);
        core_buf_put_char(state->report, '\n');
    }
}

static casecmp_entry *repeat_entry(const comparison *state) {
    casecmp_accepted *accepted = state->accepted;
    for (uint32_t index = 0; index < accepted->count && index < CASECMP_ENTRIES; index++) {
        casecmp_entry *entry = &accepted->entry[index];
        if (entry->kind == CASECMP_UNANSWERED_REPEAT && core_str_eq(entry->case_id, state->input->case_id)) return entry;
    }
    return NULL;
}

static void put_repeat(comparison *state, const casecmp_entry *entry, const char *what) {
    put_text(state, "dump line ");
    core_buf_put_u64(state->report, entry->step);
    put_text(state, what);
    core_buf_put_u64(state->report, entry->line);
    core_buf_put_char(state->report, '\n');
}

static void take_repeat(comparison *state) {
    casecmp_entry *entry = repeat_entry(state);
    if (entry == NULL) return;
    if (!casecmp_repeat_fits(state->input->dump.new_text, entry->step, entry->new_line)) {
        state->counts->differing++;
        put_repeat(state, entry, ": does not fit the unanswered-repeat entry of accepted line ");
        return;
    }
    entry->used = 1;
    state->counts->accepted++;
    state->skip_line = entry->step;
    state->strict_dump = true;
    put_repeat(state, entry, " (new only): skipped by the unanswered-repeat entry of accepted line ");
}

static void compare_all(comparison *state) {
    const casecmp_input *input = state->input;
    line_walk old_walk = {input->transcript.old_text, 0};
    line_walk new_walk = {input->transcript.new_text, 0};
    line_walk old_dump = {input->dump.old_text, 0};
    line_walk new_dump = {input->dump.new_text, 0};
    check_end(state, input->transcript.old_text, "old transcript");
    check_end(state, input->transcript.new_text, "new transcript");
    check_end(state, input->dump.old_text, "old dump");
    check_end(state, input->dump.new_text, "new dump");
    check_head(state, &old_walk, "old transcript");
    check_head(state, &new_walk, "new transcript");
    compare_lines(state, CASECMP_AT_STEP, &old_walk, &new_walk);
    take_repeat(state);
    compare_lines(state, CASECMP_AT_DUMP, &old_dump, &new_dump);
}

static bool input_valid(const casecmp_input *input) {
    const core_str_t texts[4] = {input->transcript.old_text, input->transcript.new_text, input->dump.old_text,
                                 input->dump.new_text};
    for (size_t index = 0; index < 4u; index++) {
        if (texts[index].ptr == NULL && texts[index].len > 0) {
            return false;
        }
    }
    return case_id_valid(input->case_id);
}

static void put_count(core_buf_t *report, uint64_t count, const char *what) {
    core_buf_put_u64(report, count);
    core_buf_put_str(report, core_str_from_cstr(what));
}

casecmp_verdict casecmp_run(const casecmp_input *input, casecmp_accepted *accepted, casecmp_counts *counts,
                            core_buf_t *report) {
    comparison state = {input, accepted, counts, report, 0, false};
    if (input == NULL || accepted == NULL || counts == NULL || report == NULL || !input_valid(input)) {
        return CASECMP_E_ARG;
    }
    *counts = (casecmp_counts){0, 0, 0};
    for (uint32_t index = 0; index < accepted->count && index < CASECMP_ENTRIES; index++) {
        accepted->entry[index].used = 0;
    }
    compare_all(&state);
    core_buf_put_str(report, core_str_from_cstr(counts->differing == 0 ? "pass: " : "fail: "));
    put_count(report, counts->differing, " differing, ");
    put_count(report, counts->equal, " equal, ");
    put_count(report, counts->accepted, " accepted\n");
    return counts->differing == 0 ? CASECMP_PASS : CASECMP_FAIL;
}
