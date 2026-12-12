#include "tools/parity/settle/settle.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/parity/settle/src/settle_internal.h"

typedef struct log_walk {
    core_str_t text;
    size_t index;
} log_walk;

typedef struct place {
    bool dump;
    uint64_t line;
    core_str_t number;
    core_str_t selector;
} place;

typedef struct program_state {
    log_walk walk;
    settle_table *table;
    core_buf_t *entries;
    core_buf_t *leftovers;
    uint32_t unexplained;
    uint32_t case_left;
} program_state;

static core_str_t next_line(log_walk *walk) {
    const char *feed;
    size_t end;
    if (walk->index >= walk->text.len) return (core_str_t){NULL, 0};
    feed = memchr(walk->text.ptr + walk->index, '\n', walk->text.len - walk->index);
    end = feed == NULL ? walk->text.len : (size_t)(feed - walk->text.ptr);
    core_str_t line = {walk->text.ptr + walk->index, end - walk->index};
    walk->index = end + 1u;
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

static bool read_step(core_str_t word, settle_table *table) {
    core_str_t case_part;
    core_str_t landed_part;
    settle_step *step = &table->step[table->count];
    if (table->count >= SETTLE_STEPS || !core_str_split_once(word, core_str_from_cstr(":"), &case_part, &landed_part)) return false;
    if (!core_parse_u64(case_part, &step->case_s) || !core_parse_u64(landed_part, &step->landed_s)) return false;
    table->count++;
    return true;
}

static bool read_boot(core_str_t word, settle_table *table) {
    core_str_t colon = core_str_from_cstr(":");
    core_str_t mark;
    core_str_t case_part;
    core_str_t boot_part;
    core_str_t tail;
    settle_boot *boot = &table->boot[table->boots];
    if (table->boots >= SETTLE_BOOTS || !core_str_split_once(word, colon, &mark, &tail)) return false;
    if (!core_str_split_once(tail, colon, &case_part, &tail) || !core_str_split_once(tail, colon, &boot_part, &tail)) return false;
    if (!core_parse_u64(case_part, &boot->case_s) || !core_parse_u64(boot_part, &boot->boot_s)) return false;
    if (!core_parse_u64(tail, &boot->rest_s) || boot->boot_s > boot->case_s) return false;
    table->boots++;
    return true;
}

static bool read_restart(core_str_t word, settle_table *table) {
    core_str_t mark = core_str_from_cstr("restart:");
    core_str_t second = {word.ptr + mark.len, word.len - mark.len};
    if (table->restarts >= SETTLE_RESTARTS || !core_parse_u64(second, &table->restart[table->restarts])) return false;
    table->restarts++;
    return true;
}

static bool read_zone(core_str_t word, settle_table *table) {
    core_str_t mark = core_str_from_cstr("zone:");
    core_str_t value = {word.ptr + mark.len, word.len - mark.len};
    bool west = value.len > 0 && value.ptr[0] == '-';
    uint64_t seconds = 0;
    if (west) value = (core_str_t){value.ptr + 1, value.len - 1u};
    if (table->zoned || !core_parse_u64(value, &seconds) || seconds > SETTLE_ZONE_MOST) return false;
    table->zone_s = west ? -(int64_t)seconds : (int64_t)seconds;
    table->zoned = true;
    return true;
}

static bool read_word(core_str_t word, settle_table *table) {
    if (core_str_starts_with(word, core_str_from_cstr("boot:"))) return read_boot(word, table);
    if (core_str_starts_with(word, core_str_from_cstr("restart:"))) return read_restart(word, table);
    if (core_str_starts_with(word, core_str_from_cstr("zone:"))) return read_zone(word, table);
    return read_step(word, table);
}

bool settle_table_read(core_str_t line, settle_table *table) {
    core_str_t rest = line;
    core_str_t word;
    if (table == NULL || !cut_word(&rest, &word) || !core_str_eq(word, core_str_from_cstr("settles"))) return false;
    table->count = 0;
    table->boots = 0;
    table->restarts = 0;
    table->zoned = false;
    table->zone_s = 0;
    if (!cut_word(&rest, &table->case_id)) return false;
    while (cut_word(&rest, &word)) {
        if (!read_word(word, table)) return false;
    }
    return true;
}

static bool ends_with(core_str_t text, core_str_t tail) {
    return text.len >= tail.len && memcmp(text.ptr + text.len - tail.len, tail.ptr, tail.len) == 0;
}

static core_str_t between(core_str_t line, size_t from, size_t tail) {
    return (core_str_t){line.ptr + from, line.len - from - tail};
}

static bool read_dump(core_str_t line, place *where) {
    core_str_t differs = core_str_from_cstr(": differs");
    core_str_t dump = core_str_from_cstr("dump line ");
    core_str_t open_mark = core_str_from_cstr(" (");
    size_t open = core_str_find(line, open_mark);
    where->number = between(line, dump.len, differs.len);
    if (open != CORE_NPOS && ends_with(line, core_str_from_cstr("): differs"))) {
        where->number = (core_str_t){line.ptr + dump.len, open - dump.len};
        where->selector = between(line, open + open_mark.len, differs.len + 1u);
    }
    return core_parse_u64(where->number, &where->line);
}

static bool read_place(core_str_t line, place *where) {
    core_str_t differs = core_str_from_cstr(": differs");
    core_str_t step = core_str_from_cstr("step ");
    core_str_t dump = core_str_from_cstr("dump line ");
    if (!ends_with(line, differs)) return false;
    where->dump = !core_str_starts_with(line, step);
    if (!where->dump) {
        where->number = between(line, step.len, differs.len);
        return core_parse_u64(where->number, &where->line);
    }
    return core_str_starts_with(line, dump) && read_dump(line, where);
}

static core_str_t head_of(program_state *state, const place *where, const char *kind) {
    core_buf_t head;
    if (!core_buf_init(&head, state->table->head_room, sizeof state->table->head_room)) return (core_str_t){NULL, 0};
    core_buf_put_str(&head, core_str_from_cstr("case "));
    core_buf_put_str(&head, state->table->case_id);
    core_buf_put_str(&head, core_str_from_cstr(where->dump ? " dump " : " step "));
    core_buf_put_str(&head, where->dump ? where->selector : where->number);
    if (kind != NULL) {
        core_buf_put_char(&head, ' ');
        core_buf_put_str(&head, core_str_from_cstr(kind));
    }
    return core_buf_overflow(&head) ? (core_str_t){NULL, 0} : core_buf_str(&head);
}

static place exchange_place(void) {
    return (place){true, 0, {NULL, 0}, core_str_from_cstr("exchange")};
}

static core_str_t first_word(core_str_t line) {
    const char *space = line.len == 0 ? NULL : memchr(line.ptr, ' ', line.len);
    return space == NULL ? line : (core_str_t){line.ptr, (size_t)(space - line.ptr)};
}

static bool side_of(core_str_t line, const char *name, core_str_t *text, bool *present) {
    core_str_t lead = core_str_from_cstr(name);
    core_str_t mark = core_str_from_cstr(": ");
    core_str_t rest;
    if (!core_str_starts_with(line, lead)) return false;
    rest = (core_str_t){line.ptr + lead.len, line.len - lead.len};
    *present = core_str_starts_with(rest, mark);
    *text = *present ? (core_str_t){rest.ptr + mark.len, rest.len - mark.len} : (core_str_t){NULL, 0};
    return *present || core_str_eq(rest, core_str_from_cstr(" none"));
}

static void leave(program_state *state, core_str_t head, const char *reason, const settle_pair *pair) {
    state->unexplained++;
    settle_write_leftover(state->leftovers, head, core_str_from_cstr(reason), pair);
}

static void write_single(program_state *state, core_str_t head, const settle_pair *pair) {
    if (pair->explained) {
        settle_write_entry(state->entries, head, pair);
        return;
    }
    leave(state, head, "unexplained", pair);
}

static bool casecmp_takes(const settle_pair *pair) {
    settle_exchange old_item;
    settle_exchange new_item;
    if (!settle_exchange_of(pair->old_text, &old_item) || !settle_exchange_of(pair->new_text, &new_item)) return false;
    return core_str_eq(old_item.call, new_item.call) || (old_item.read && new_item.read);
}

static void write_polled(program_state *state, const settle_pair *pair) {
    place where = exchange_place();
    if (!pair->has_old || !pair->has_new) {
        settle_write_entry(state->entries, head_of(state, &where, "poll-edge"), pair);
        return;
    }
    if (!casecmp_takes(pair)) {
        leave(state, head_of(state, &where, NULL), "poll, a moved call that is not a read", pair);
        return;
    }
    settle_write_entry(state->entries, head_of(state, &where, NULL), pair);
}

static void write_judged(program_state *state, uint32_t first, uint32_t count, const settle_pair *cut) {
    settle_poll *poll = &state->table->poll;
    place where = exchange_place();
    settle_write_offsets(state->entries, state->table->case_id, poll);
    if (cut != NULL) settle_write_cut(state->entries, state->table->case_id, cut);
    for (uint32_t index = first; index < first + count; index++) {
        if (cut != NULL) {
            settle_write_entry(state->entries, head_of(state, &where, "restart-cut"), &poll->pair[index]);
        } else {
            write_polled(state, &poll->pair[index]);
        }
    }
}

static bool cut_fits(program_state *state, uint32_t first, uint32_t count, uint32_t *cut) {
    settle_poll *poll = &state->table->poll;
    if (state->table->restarts == 0 || state->case_left != 0 || !settle_cut_find(poll, first, count, cut)) return false;
    poll->skip_pair = *cut;
    return settle_poll_judge(poll, first, count);
}

static void write_block(program_state *state, uint32_t first, uint32_t count) {
    settle_poll *poll = &state->table->poll;
    place where = exchange_place();
    uint32_t cut = 0;
    poll->skip_pair = UINT32_MAX;
    if (settle_poll_judge(poll, first, count)) {
        write_judged(state, first, count, NULL);
        return;
    }
    if (cut_fits(state, first, count, &cut)) {
        write_judged(state, first, count, &poll->pair[cut]);
        return;
    }
    for (uint32_t index = first; index < first + count; index++) write_single(state, head_of(state, &where, NULL), &poll->pair[index]);
}

static uint32_t block_length(const settle_poll *poll, uint32_t first) {
    uint32_t count = 1u;
    while (first + count < poll->pairs && poll->pair[first + count].line == poll->pair[first + count - 1u].line + 1u) count++;
    return count;
}

static bool blocks_fit(program_state *state) {
    settle_poll *poll = &state->table->poll;
    uint32_t first = 0;
    while (first < poll->pairs) {
        uint32_t count = block_length(poll, first);
        uint32_t cut = 0;
        poll->skip_pair = UINT32_MAX;
        if (!settle_poll_judge(poll, first, count) && !cut_fits(state, first, count, &cut)) return false;
        first += count;
    }
    return true;
}

static core_str_t repeat_head(program_state *state, uint64_t line) {
    char room[SETTLE_KIND_BYTES];
    core_buf_t kind;
    place where = exchange_place();
    if (!core_buf_init(&kind, room, sizeof room)) return (core_str_t){NULL, 0};
    core_buf_put_str(&kind, core_str_from_cstr("unanswered-repeat "));
    core_buf_put_u64(&kind, line);
    return head_of(state, &where, core_buf_cstr(&kind));
}

static void write_held(program_state *state, bool taken) {
    settle_table *table = state->table;
    for (uint32_t index = 0; index < table->helds; index++) {
        place where = {false, 0, table->held_number[index], {NULL, 0}};
        if (!taken) {
            state->case_left++;
            leave(state, head_of(state, &where, NULL), "unexplained", &table->held[index]);
            continue;
        }
        settle_write_repeat(state->entries, table->case_id, &table->held[index], table->held_number[index]);
        settle_write_entry(state->entries, head_of(state, &where, NULL), &table->held[index]);
    }
    table->helds = 0;
}

static bool write_repeat(program_state *state) {
    settle_poll *poll = &state->table->poll;
    settle_pair pair;
    uint32_t index = 0;
    if (poll->pairs == 0 || state->case_left != 0 || blocks_fit(state) || !settle_repeat_find(poll, &index)) return false;
    pair = poll->pair[index];
    pair.has_old = false;
    settle_write_repeat(state->entries, state->table->case_id, &pair, (core_str_t){NULL, 0});
    settle_write_entry(state->entries, repeat_head(state, pair.line), &pair);
    return true;
}

static void flush(program_state *state) {
    settle_poll *poll = &state->table->poll;
    uint32_t first = 0;
    bool taken = write_repeat(state);
    while (!taken && first < poll->pairs) {
        uint32_t count = block_length(poll, first);
        write_block(state, first, count);
        first += count;
    }
    write_held(state, taken);
    poll->pairs = 0;
}

static bool hold_pair(program_state *state, const place *where, const settle_pair *pair) {
    settle_poll *poll = &state->table->poll;
    if (!where->dump || !core_str_eq(where->selector, core_str_from_cstr("exchange")) || poll->pairs >= SETTLE_PAIRS) return false;
    poll->pair[poll->pairs] = *pair;
    poll->pairs++;
    return true;
}

static bool read_sides(program_state *state, place *where, settle_pair *pair) {
    pair->old_line = next_line(&state->walk);
    pair->new_line = next_line(&state->walk);
    if (!side_of(pair->old_line, "old", &pair->old_text, &pair->has_old)) return false;
    if (!side_of(pair->new_line, "new", &pair->new_text, &pair->has_new)) return false;
    if (where->dump && where->selector.len == 0) where->selector = first_word(pair->has_old ? pair->old_text : pair->new_text);
    return true;
}

static bool explained(const settle_table *table, settle_pair *pair) {
    if (table->case_id.len == 0 || !pair->has_old || !pair->has_new) return false;
    return settle_explain(table, pair->old_text, pair->new_text, &pair->why);
}

static bool website_only(settle_table *table, const settle_pair *pair) {
    core_str_t old_masked;
    core_str_t new_masked;
    settle_why why;
    if (!pair->has_old || !pair->has_new) return false;
    if (!settle_website_masked(pair->old_text, table->mask_old, sizeof table->mask_old, &old_masked)) return false;
    if (!settle_website_masked(pair->new_text, table->mask_new, sizeof table->mask_new, &new_masked)) return false;
    return core_str_eq(old_masked, new_masked) || settle_explain(table, old_masked, new_masked, &why);
}

static bool hold_step(program_state *state, const place *where, const settle_pair *pair) {
    settle_table *table = state->table;
    if (where->dump || pair->explained || table->helds >= SETTLE_HELD || !website_only(table, pair)) return false;
    table->held[table->helds] = *pair;
    table->held_number[table->helds] = where->number;
    table->helds++;
    return true;
}

static void judge_pair(program_state *state, place *where) {
    settle_pair pair = {.line = where->line};
    bool known = state->table->case_id.len > 0;
    bool formed = read_sides(state, where, &pair);
    pair.explained = formed && explained(state->table, &pair);
    if (formed && known && hold_pair(state, where, &pair)) return;
    if (formed && known && hold_step(state, where, &pair)) return;
    state->case_left += pair.explained ? 0u : 1u;
    write_single(state, head_of(state, where, NULL), &pair);
}

static void walk_line(program_state *state, core_str_t line) {
    place where = {false, 0, {NULL, 0}, {NULL, 0}};
    if (read_place(line, &where)) {
        judge_pair(state, &where);
        return;
    }
    if (!core_str_starts_with(line, core_str_from_cstr("settles "))) return;
    flush(state);
    state->case_left = 0;
    if (!settle_table_read(line, state->table)) state->table->case_id = (core_str_t){NULL, 0};
}

settle_exit settle_program(core_str_t log, settle_table *table, core_buf_t *entries, core_buf_t *leftovers) {
    program_state state = {{log, 0}, table, entries, leftovers, 0, 0};
    if (table == NULL || entries == NULL || leftovers == NULL || (log.ptr == NULL && log.len > 0)) return SETTLE_EXIT_ERROR;
    table->count = 0;
    table->boots = 0;
    table->restarts = 0;
    table->poll.pairs = 0;
    table->helds = 0;
    table->case_id = (core_str_t){NULL, 0};
    while (state.walk.index < log.len) walk_line(&state, next_line(&state.walk));
    flush(&state);
    if (core_buf_overflow(entries) || core_buf_overflow(leftovers)) return SETTLE_EXIT_ERROR;
    return state.unexplained == 0 ? SETTLE_EXIT_EXPLAINED : SETTLE_EXIT_LEFTOVERS;
}
