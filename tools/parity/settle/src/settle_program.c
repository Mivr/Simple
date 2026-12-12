#include "tools/parity/settle/settle.h"

#include <string.h>

#include "lib/base/core/parse.h"

typedef struct log_walk {
    core_str_t text;
    size_t at;
} log_walk;

enum { HEAD_BYTES = 256 };

typedef struct side_pair {
    core_str_t old_text;
    core_str_t new_text;
} side_pair;

typedef struct program_state {
    log_walk walk;
    settle_table *table;
    core_buf_t *entries;
    core_buf_t *leftovers;
    uint32_t unexplained;
} program_state;

static core_str_t next_line(log_walk *walk) {
    const char *feed;
    size_t end;
    if (walk->at >= walk->text.len) return (core_str_t){NULL, 0};
    feed = memchr(walk->text.ptr + walk->at, '\n', walk->text.len - walk->at);
    end = feed == NULL ? walk->text.len : (size_t)(feed - walk->text.ptr);
    core_str_t line = {walk->text.ptr + walk->at, end - walk->at};
    walk->at = end + 1u;
    return line;
}

static bool cut_word(core_str_t *rest, core_str_t *word) {
    core_str_t space = core_str_from_cstr(" ");
    core_str_t whole = *rest;
    if (rest->len == 0) return false;
    if (!core_str_split_once(whole, space, word, rest)) {
        *word = whole;
        *rest = (core_str_t){NULL, 0};
    }
    return word->len > 0;
}

static bool read_step(core_str_t word, settle_step *step) {
    core_str_t case_part;
    core_str_t landed_part;
    if (!core_str_split_once(word, core_str_from_cstr(":"), &case_part, &landed_part)) return false;
    return core_parse_u64(case_part, &step->case_s) && core_parse_u64(landed_part, &step->landed_s);
}

bool settle_table_read(core_str_t line, settle_table *table) {
    core_str_t rest = line;
    core_str_t word;
    if (table == NULL || !cut_word(&rest, &word) || !core_str_eq(word, core_str_from_cstr("settles"))) return false;
    table->count = 0;
    if (!cut_word(&rest, &table->case_id)) return false;
    while (cut_word(&rest, &word)) {
        if (table->count >= SETTLE_STEPS || !read_step(word, &table->step[table->count])) return false;
        table->count++;
    }
    return true;
}

static bool ends_with(core_str_t text, core_str_t tail) {
    return text.len >= tail.len && memcmp(text.ptr + text.len - tail.len, tail.ptr, tail.len) == 0;
}

static core_str_t between(core_str_t line, size_t from, size_t tail) {
    return (core_str_t){line.ptr + from, line.len - from - tail};
}

static bool put_place(core_str_t line, core_buf_t *head) {
    core_str_t differs = core_str_from_cstr(": differs");
    core_str_t step = core_str_from_cstr("step ");
    core_str_t dump = core_str_from_cstr("dump line ");
    core_str_t open_mark = core_str_from_cstr(" (");
    size_t open;
    if (!ends_with(line, differs)) return false;
    if (core_str_starts_with(line, step)) {
        core_buf_put_str(head, core_str_from_cstr(" step "));
        core_buf_put_str(head, between(line, step.len, differs.len));
        return true;
    }
    open = core_str_find(line, open_mark);
    if (!core_str_starts_with(line, dump) || open == CORE_NPOS || !ends_with(line, core_str_from_cstr("): differs"))) return false;
    core_buf_put_str(head, core_str_from_cstr(" dump "));
    core_buf_put_str(head, between(line, open + open_mark.len, differs.len + 1u));
    return true;
}

static bool side_text(core_str_t line, const char *lead, core_str_t *text) {
    core_str_t prefix = core_str_from_cstr(lead);
    if (!core_str_starts_with(line, prefix)) return false;
    *text = (core_str_t){line.ptr + prefix.len, line.len - prefix.len};
    return true;
}

static void put_entry(core_buf_t *out, core_str_t head, const settle_step *match, const side_pair *sides) {
    core_buf_put_str(out, core_str_from_cstr("# settle "));
    core_buf_put_u64(out, match->case_s);
    core_buf_put_str(out, core_str_from_cstr(" to "));
    core_buf_put_u64(out, match->landed_s);
    core_buf_put_char(out, '\n');
    core_buf_put_str(out, head);
    core_buf_put_str(out, core_str_from_cstr("\nold "));
    core_buf_put_str(out, sides->old_text);
    core_buf_put_str(out, core_str_from_cstr("\nnew "));
    core_buf_put_str(out, sides->new_text);
    core_buf_put_char(out, '\n');
}

static void put_leftover(program_state *state, core_str_t head, core_str_t old_line, core_str_t new_line) {
    core_buf_t *out = state->leftovers;
    state->unexplained++;
    core_buf_put_str(out, head);
    core_buf_put_str(out, core_str_from_cstr(": unexplained\n"));
    core_buf_put_str(out, old_line);
    core_buf_put_char(out, '\n');
    core_buf_put_str(out, new_line);
    core_buf_put_char(out, '\n');
}

static void judge_pair(program_state *state, core_str_t head) {
    core_str_t old_line = next_line(&state->walk);
    core_str_t new_line = next_line(&state->walk);
    side_pair sides = {{NULL, 0}, {NULL, 0}};
    settle_step match = {0, 0};
    bool paired = side_text(old_line, "old: ", &sides.old_text) && side_text(new_line, "new: ", &sides.new_text);
    if (paired && state->table->case_id.len > 0 && settle_explain(state->table, sides.old_text, sides.new_text, &match)) {
        put_entry(state->entries, head, &match, &sides);
        return;
    }
    put_leftover(state, head, old_line, new_line);
}

static void walk_line(program_state *state, core_str_t line) {
    char head_room[HEAD_BYTES];
    core_buf_t head;
    if (core_str_starts_with(line, core_str_from_cstr("settles "))) {
        if (!settle_table_read(line, state->table)) state->table->case_id = (core_str_t){NULL, 0};
        return;
    }
    if (!core_buf_init(&head, head_room, sizeof head_room)) return;
    core_buf_put_str(&head, core_str_from_cstr("case "));
    core_buf_put_str(&head, state->table->case_id);
    if (put_place(line, &head) && !core_buf_overflow(&head)) judge_pair(state, core_buf_str(&head));
}

settle_exit settle_program(core_str_t log, settle_table *table, core_buf_t *entries, core_buf_t *leftovers) {
    program_state state = {{log, 0}, table, entries, leftovers, 0};
    if (table == NULL || entries == NULL || leftovers == NULL || (log.ptr == NULL && log.len > 0)) return SETTLE_EXIT_ERROR;
    table->count = 0;
    table->case_id = (core_str_t){NULL, 0};
    while (state.walk.at < log.len) walk_line(&state, next_line(&state.walk));
    if (core_buf_overflow(entries) || core_buf_overflow(leftovers)) return SETTLE_EXIT_ERROR;
    return state.unexplained == 0 ? SETTLE_EXIT_EXPLAINED : SETTLE_EXIT_LEFTOVERS;
}
