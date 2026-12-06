#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { NIGHT_SHAPE_HEAD = 1, NIGHT_SHAPE_EVENT, NIGHT_SHAPE_LINE, NIGHT_SHAPE_MORE };

enum { NIGHT_KEY_COUNT = 1, NIGHT_KEY_DAY, NIGHT_KEY_ID, NIGHT_KEY_NAME, NIGHT_KEY_TIME, NIGHT_KEY_TABLE };

enum { NIGHT_KEY_PARTY = 7, NIGHT_KEY_OFFSET, NIGHT_KEY_HOUR, NIGHT_KEY_MINUTE };

enum {
    NIGHT_BUDGET = 24000,
    NIGHT_CLOSING_RESERVE = 200,
    NIGHT_LIST_CAP = 64,
    NIGHT_EVENTS = 8,
    NIGHT_PER_EVENT = 60,
    NIGHT_NAME_MAX = 128,
    NIGHT_ID_BYTES = 37,
    NIGHT_TABLE_BYTES = 8,
    NIGHT_TIME_BYTES = 17,
    NIGHT_PAGES_MAX = 40,
    NIGHT_COMPARED_BYTES = 192452
};

typedef struct night_line {
    char identity[NIGHT_ID_BYTES];
    char table[NIGHT_TABLE_BYTES];
    uint16_t arrival;
    uint8_t party;
    uint8_t mark;
    core_str_t name;
} night_line;

typedef struct night_event {
    char identity[NIGHT_ID_BYTES];
    char starts[NIGHT_TIME_BYTES];
    const char *name;
    uint32_t count;
    const night_line *lines;
} night_event;

typedef struct night_subject {
    const char *day;
    uint32_t event_count;
    const night_event *events;
    uint64_t offset;
} night_subject;

typedef struct night_walk {
    uint64_t offset;
    uint64_t position;
    uint64_t resume;
    bool stopped;
} night_walk;

typedef struct night_view {
    rows *builder;
    night_walk walk;
} night_view;

static const char *const night_marks[] = {"in sync", "change waiting", "last change failed"};
static char night_names[NIGHT_NAME_MAX + 1];
static night_line night_lines[NIGHT_EVENTS * NIGHT_PER_EVENT];
static night_event night_events[NIGHT_EVENTS];
static char oracle_storage[ROWS_TEXT_MAX];

static void night_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, NIGHT_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1 ? one : many);
}

static void night_two_digits(rows *builder, uint8_t key, uint32_t value) {
    if (value % 100u < 10u) rows_literal(builder, "0");
    rows_unsigned(builder, key, value % 100u);
}

static void night_view_line(rows *builder, const night_line *line) {
    rows_begin(builder, NIGHT_SHAPE_LINE);
    rows_text(builder, NIGHT_KEY_ID, core_str_from_cstr(line->identity));
    rows_literal(builder, " | ");
    night_two_digits(builder, NIGHT_KEY_HOUR, line->arrival / 60u);
    rows_literal(builder, ":");
    night_two_digits(builder, NIGHT_KEY_MINUTE, line->arrival % 60u);
    rows_literal(builder, " | table ");
    rows_text(builder, NIGHT_KEY_TABLE, core_str_from_cstr(line->table));
    rows_literal(builder, " | party ");
    rows_unsigned(builder, NIGHT_KEY_PARTY, line->party);
    rows_literal(builder, " | ");
    rows_text(builder, NIGHT_KEY_NAME, line->name);
    rows_literal(builder, " | active | ");
    rows_literal(builder, night_marks[line->mark]);
    rows_literal(builder, "\n");
}

static bool night_view_fits(rows *builder, const rows *mark) {
    if (rows_shown(builder) <= NIGHT_BUDGET - NIGHT_CLOSING_RESERVE) return true;
    rows_restore(builder, mark);
    return false;
}

static bool night_view_header(rows *builder, const night_event *event) {
    rows mark = *builder;
    rows_begin(builder, NIGHT_SHAPE_EVENT);
    night_put_count(builder, event->count, "reservation", "reservations");
    rows_literal(builder, " for event ");
    rows_text(builder, NIGHT_KEY_ID, core_str_from_cstr(event->identity));
    rows_literal(builder, " \"");
    rows_text(builder, NIGHT_KEY_NAME, core_str_from_cstr(event->name));
    rows_literal(builder, "\", starts ");
    rows_text(builder, NIGHT_KEY_TIME, core_str_from_cstr(event->starts));
    rows_literal(builder, ".\n");
    return night_view_fits(builder, &mark);
}

static void night_stop(night_walk *walk, uint64_t position) {
    walk->stopped = true;
    walk->resume = position;
}

static void night_view_lines(night_view *view, const night_event *event, uint64_t first) {
    uint64_t last = first + NIGHT_LIST_CAP < event->count ? first + NIGHT_LIST_CAP : event->count;
    for (uint64_t index = first; index < last; index++) {
        rows mark = *view->builder;
        night_view_line(view->builder, &event->lines[index]);
        if (night_view_fits(view->builder, &mark)) continue;
        night_stop(&view->walk, view->walk.position + index);
        return;
    }
    if (last < event->count) night_stop(&view->walk, view->walk.position + last);
}

static void night_view_event(night_view *view, const night_event *event) {
    night_walk *walk = &view->walk;
    uint64_t end = walk->position + event->count;
    uint64_t first = walk->offset > walk->position ? walk->offset - walk->position : 0;
    if (walk->stopped) return;
    if (end <= walk->offset && (event->count > 0 || walk->position < walk->offset)) {
        walk->position = end;
        return;
    }
    if (!night_view_header(view->builder, event)) {
        night_stop(walk, walk->position + first);
        return;
    }
    night_view_lines(view, event, first);
    if (!walk->stopped) walk->position = end;
}

static uint64_t night_total(const night_subject *night) {
    uint64_t total = 0;
    for (uint32_t index = 0; index < night->event_count; index++) total += night->events[index].count;
    return total;
}

static void night_view_closing(night_view *view, uint64_t total) {
    if (!view->walk.stopped) return;
    rows_begin(view->builder, NIGHT_SHAPE_MORE);
    night_put_count(view->builder, total - view->walk.resume, "more reservation", "more reservations");
    rows_literal(view->builder, " not shown; call list_reservations with offset ");
    rows_unsigned(view->builder, NIGHT_KEY_OFFSET, view->walk.resume);
    rows_literal(view->builder, " and the same other arguments to see them.\n");
}

static void night_fill(rows *builder, const void *subject) {
    const night_subject *night = subject;
    night_view view = {.builder = builder, .walk = {.offset = night->offset}};
    uint64_t total = night_total(night);
    rows_begin(builder, NIGHT_SHAPE_HEAD);
    if (night->event_count == 0) {
        rows_literal(builder, "No events on ");
        rows_text(builder, NIGHT_KEY_DAY, core_str_from_cstr(night->day));
        rows_literal(builder, ".\n");
        return;
    }
    night_put_count(builder, total, "reservation", "reservations");
    rows_literal(builder, " on ");
    rows_text(builder, NIGHT_KEY_DAY, core_str_from_cstr(night->day));
    rows_literal(builder, " in ");
    night_put_count(builder, night->event_count, "event", "events");
    rows_literal(builder, ".\n");
    for (uint32_t index = 0; index < night->event_count; index++) night_view_event(&view, &night->events[index]);
    night_view_closing(&view, total);
}

typedef struct oracle_run {
    core_buf_t *text;
    night_walk walk;
} oracle_run;

static void oracle_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

static void oracle_count(core_buf_t *text, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    oracle_put(text, count == 1 ? one : many);
}

static void oracle_two_digits(core_buf_t *text, uint32_t value) {
    core_buf_put_char(text, (char)('0' + value / 10u % 10u));
    core_buf_put_char(text, (char)('0' + value % 10u));
}

static void oracle_line(core_buf_t *text, const night_line *line) {
    oracle_put(text, line->identity);
    oracle_put(text, " | ");
    oracle_two_digits(text, line->arrival / 60u);
    core_buf_put_char(text, ':');
    oracle_two_digits(text, line->arrival % 60u);
    oracle_put(text, " | table ");
    oracle_put(text, line->table);
    oracle_put(text, " | party ");
    core_buf_put_u64(text, line->party);
    oracle_put(text, " | ");
    core_buf_put_str(text, line->name);
    oracle_put(text, " | ");
    oracle_put(text, "active");
    oracle_put(text, " | ");
    oracle_put(text, night_marks[line->mark]);
    oracle_put(text, "\n");
}

static bool oracle_over(const oracle_run *run) {
    return core_buf_len(run->text) > NIGHT_BUDGET - NIGHT_CLOSING_RESERVE;
}

static bool oracle_header(oracle_run *run, const night_event *event) {
    size_t before = core_buf_len(run->text);
    oracle_count(run->text, event->count, "reservation", "reservations");
    oracle_put(run->text, " for event ");
    oracle_put(run->text, event->identity);
    oracle_put(run->text, " \"");
    oracle_put(run->text, event->name);
    oracle_put(run->text, "\"");
    oracle_put(run->text, ", starts ");
    oracle_put(run->text, event->starts);
    oracle_put(run->text, ".\n");
    if (!oracle_over(run)) return true;
    core_buf_truncate(run->text, before);
    return false;
}

static void oracle_lines(oracle_run *run, const night_event *event, uint64_t first) {
    uint64_t want = first + NIGHT_LIST_CAP;
    uint64_t last = event->count < want ? event->count : want;
    for (uint64_t index = first; index < last; index++) {
        size_t before = core_buf_len(run->text);
        oracle_line(run->text, &event->lines[index]);
        if (!oracle_over(run)) continue;
        core_buf_truncate(run->text, before);
        night_stop(&run->walk, run->walk.position + index);
        return;
    }
    if (last < event->count) night_stop(&run->walk, run->walk.position + last);
}

static void oracle_event(oracle_run *run, const night_event *event) {
    night_walk *walk = &run->walk;
    uint64_t end = walk->position + event->count;
    uint64_t first = walk->offset > walk->position ? (walk->offset - walk->position) : 0;
    if (walk->stopped) return;
    if (end <= walk->offset && (event->count > 0 || walk->position < walk->offset)) {
        walk->position = end;
        return;
    }
    if (!oracle_header(run, event)) {
        night_stop(walk, walk->position + first);
        return;
    }
    oracle_lines(run, event, first);
    if (!walk->stopped) walk->position = end;
}

static uint64_t oracle_night(core_buf_t *text, const night_subject *night) {
    oracle_run run = {.text = text, .walk = {.offset = night->offset}};
    uint64_t total = night_total(night);
    oracle_count(text, total, "reservation", "reservations");
    oracle_put(text, " on ");
    oracle_put(text, night->day);
    oracle_put(text, " in ");
    oracle_count(text, night->event_count, "event", "events");
    oracle_put(text, ".\n");
    for (uint32_t index = 0; index < night->event_count; index++) oracle_event(&run, &night->events[index]);
    if (!run.walk.stopped) return 0;
    oracle_count(text, total - run.walk.resume, "more reservation", "more reservations");
    oracle_put(text, " not shown; call list_reservations with offset ");
    core_buf_put_u64(text, run.walk.resume);
    oracle_put(text, " and the same other arguments to see them.\n");
    return run.walk.resume;
}

static void night_make_line(night_line *line, uint32_t number, uint32_t name_length) {
    (void)snprintf(line->identity, sizeof line->identity, "2b7e1516-28ae-4d2a-9f15-%012u", number + 1u);
    (void)snprintf(line->table, sizeof line->table, "t-%03u", number % 1000u);
    line->arrival = (uint16_t)(1200u + number % 60u);
    line->party = (uint8_t)(2u + number % 5u);
    line->mark = (uint8_t)(number % 7u == 3u ? 1u : number % 11u == 5u ? 2u : 0u);
    line->name = (core_str_t){night_names, name_length};
}

static night_subject night_crowd(uint32_t name_spread) {
    memset(night_names, 'x', NIGHT_NAME_MAX);
    for (uint32_t event = 0; event < NIGHT_EVENTS; event++) {
        night_event *entry = &night_events[event];
        (void)snprintf(entry->identity, sizeof entry->identity, "6f1c2d3e-4a5b-4c6d-8e7f-%012u", 0x80u + event);
        (void)snprintf(entry->starts, sizeof entry->starts, "2026-12-%02u %02u:%02u", 19u + (22u + event / 2u) / 24u,
                       (22u + event / 2u) % 24u, event % 2u * 30u);
        entry->name = "Crowded";
        entry->count = NIGHT_PER_EVENT;
        entry->lines = &night_lines[event * NIGHT_PER_EVENT];
        for (uint32_t index = 0; index < NIGHT_PER_EVENT; index++) {
            uint32_t number = event * NIGHT_PER_EVENT + index;
            uint32_t length = NIGHT_NAME_MAX - (name_spread == 0 ? 0 : number * 37u % name_spread);
            night_make_line(&night_lines[number], number, length);
        }
    }
    return (night_subject){.day = "2026-12-19", .event_count = NIGHT_EVENTS, .events = night_events};
}

static const char *night_oracle_text(const night_subject *night, uint64_t *resume) {
    core_buf_t text;
    if (!core_buf_init(&text, oracle_storage, sizeof oracle_storage)) return "oracle: no buffer";
    *resume = oracle_night(&text, night);
    return core_buf_overflow(&text) ? "oracle: overflow" : core_buf_cstr(&text);
}

static uint64_t night_pages_agree(ctest_t *test, night_subject night) {
    uint64_t resume = 0;
    uint64_t compared = 0;
    uint32_t pages = 0;
    do {
        const char *expected = night_oracle_text(&night, &resume);
        const char *rendered = kit_text_of(night_fill, &night);
        CHECK_EQ_STR(test, rendered, expected);
        CHECK(test, core_str_from_cstr(rendered).len <= NIGHT_BUDGET);
        compared += core_str_from_cstr(expected).len;
        night.offset = resume;
        pages++;
    } while (resume != 0 && pages < NIGHT_PAGES_MAX);
    CHECK(test, pages > 2);
    CHECK_EQ_U64(test, resume, 0);
    return compared;
}

static void t_a_busy_night_is_cut_at_the_budget_as_today(ctest_t *test) {
    (void)night_pages_agree(test, night_crowd(0));
}

static void t_names_of_many_lengths_cut_as_today(ctest_t *test) {
    (void)night_pages_agree(test, night_crowd(97));
}

static void t_the_budget_page_takes_108_lines_of_view_code_and_no_helper(ctest_t *test) {
    uint64_t compared = night_pages_agree(test, night_crowd(0)) + night_pages_agree(test, night_crowd(97));
    CHECK_EQ_U64(test, compared, NIGHT_COMPARED_BYTES);
}

static void t_the_cut_ends_with_the_more_line(ctest_t *test) {
    night_subject night = night_crowd(0);
    core_str_t text = core_str_from_cstr(kit_text_of(night_fill, &night));
    core_str_t more = core_str_from_cstr(" not shown; call list_reservations with offset ");
    CHECK(test, text.len > 23000 && text.len <= NIGHT_BUDGET);
    CHECK(test, core_str_find(text, more) != CORE_NPOS);
    CHECK(test, text.ptr[text.len - 1] == '\n');
}

static void t_a_night_without_events_says_so(ctest_t *test) {
    night_subject night = {.day = "2026-12-20", .event_count = 0, .events = night_events};
    CHECK_EQ_STR(test, kit_text_of(night_fill, &night), "No events on 2026-12-20.\n");
}

CTEST_SUITE("rows_budget", {"a_busy_night_is_cut_at_the_budget_as_today", t_a_busy_night_is_cut_at_the_budget_as_today},
            {"names_of_many_lengths_cut_as_today", t_names_of_many_lengths_cut_as_today},
            {"the_budget_page_takes_108_lines_of_view_code_and_no_helper",
             t_the_budget_page_takes_108_lines_of_view_code_and_no_helper},
            {"the_cut_ends_with_the_more_line", t_the_cut_ends_with_the_more_line},
            {"a_night_without_events_says_so", t_a_night_without_events_says_so})
