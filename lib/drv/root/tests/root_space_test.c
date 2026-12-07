#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

enum { LOW_AT = 3, BACK_AT = 400, TURNS = 600 };

static uint32_t low_from;
static uint32_t back_from;
static uint64_t low_free;

static void squeeze(uint32_t turn) {
    evhost_space space;
    if (!fx_memory.listening) return;
    if (low_from == 0 && turn >= LOW_AT) {
        low_from = turn;
        (void)evhost_space_read(&fx_memory.host, &space);
        low_free = (space.step_mark + space.push_mark) / 2u;
        fx_data_room(low_free);
    }
    if (back_from == 0 && turn >= BACK_AT) {
        back_from = turn;
        fx_data_room_back();
    }
}

static void begin(void) {
    root_fx_reset();
    low_from = 0;
    back_from = 0;
    fx_on_turn = squeeze;
}

static uint32_t low_lines(uint64_t *first_ms, uint64_t *last_ms, uint64_t *least_gap) {
    uint32_t count = 0;
    uint64_t previous = 0;
    *least_gap = UINT64_MAX;
    for (uint32_t index = 0; index < fx_line_count(); index++) {
        const fx_line *line = fx_line_at(index);
        if (strstr(line->text, "low disk space") == NULL) continue;
        if (count == 0) *first_ms = line->said_ms;
        if (count > 0 && line->said_ms - previous < *least_gap) *least_gap = line->said_ms - previous;
        previous = line->said_ms;
        *last_ms = line->said_ms;
        count++;
    }
    return count;
}

static void t_low_space_is_said_once_a_minute(ctest_t *test) {
    uint64_t first_ms = 0;
    uint64_t last_ms = 0;
    uint64_t least_gap = 0;
    uint32_t count;
    begin();
    CHECK_EQ_I64(test, fx_serve(TURNS), ROOT_EXIT_OK);
    CHECK(test, low_from > 0 && back_from > 0);
    count = low_lines(&first_ms, &last_ms, &least_gap);
    CHECK(test, count >= 3);
    CHECK(test, least_gap >= ROOT_LOW_SPACE_EVERY_MS);
    CHECK(test, (last_ms - first_ms) / ROOT_LOW_SPACE_EVERY_MS + 1u >= count);
    CHECK(test, (last_ms - first_ms) / ROOT_LOW_SPACE_EVERY_MS <= count);
}

static const fx_line *last_low_line(void) {
    const fx_line *line = NULL;
    for (uint32_t index = 0; index < fx_line_count(); index++) {
        if (strstr(fx_line_at(index)->text, "low disk space") != NULL) line = fx_line_at(index);
    }
    return line;
}

static void check_low_line(ctest_t *test, const fx_line *line) {
    static const char head[] = "demo: low disk space: ";
    char expected[160];
    unsigned long long free_bytes = 0;
    CHECK(test, line->error);
    CHECK(test, strncmp(line->text, head, sizeof head - 1u) == 0);
    CHECK(test, sscanf(line->text + sizeof head - 1u, "%llu", &free_bytes) == 1);
    CHECK(test, free_bytes <= low_free);
    CHECK(test, free_bytes + FX_STEP_BYTES > low_free);
    CHECK(test, snprintf(expected, sizeof expected, "%s%llu bytes free, %llu needed to take new requests; waiting", head,
                         free_bytes, (unsigned long long)fx_push_mark()) > 0);
    CHECK_EQ_STR(test, line->text, expected);
}

static void t_the_low_space_line_names_free_and_needed_bytes(ctest_t *test) {
    const fx_line *line;
    begin();
    CHECK_EQ_I64(test, fx_serve(LOW_AT + 8), ROOT_EXIT_OK);
    CHECK(test, low_free < fx_push_mark());
    line = last_low_line();
    CHECK(test, line != NULL);
    if (line != NULL) check_low_line(test, line);
    CHECK_EQ_U64(test, fx_said_count("low disk space"), 1);
    CHECK(test, !fx_said("disk space recovered"));
}

static void t_recovered_space_is_said_once(ctest_t *test) {
    begin();
    CHECK_EQ_I64(test, fx_serve(TURNS), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_said_count("disk space recovered"), 1);
    CHECK(test, fx_said_error("demo: disk space recovered"));
    CHECK(test, strstr(fx_line_at(fx_line_count() - 1u)->text, "disk space recovered") != NULL);
}

static evhost_space seen_space;
static bool space_seen;

static void read_space(uint32_t turn) {
    (void)turn;
    if (fx_memory.listening) space_seen = evhost_space_read(&fx_memory.host, &seen_space);
}

static void t_the_push_mark_counts_the_drain_bound(ctest_t *test) {
    root_fx_reset();
    space_seen = false;
    fx_on_turn = read_space;
    CHECK_EQ_I64(test, fx_serve(2), ROOT_EXIT_OK);
    CHECK(test, space_seen);
    CHECK_EQ_U64(test, seen_space.push_mark, fx_push_mark());
    CHECK_EQ_U64(test, fx_memory.hosting.reserve_bytes, (uint64_t)FX_INBOX_INPUTS * FX_STEP_BYTES);
    CHECK_EQ_U64(test, fx_memory.hosting.refusal_limit, ROOT_REFUSAL_LIMIT);
}

CTEST_SUITE("root_space",
            {"low_space_is_said_once_a_minute", t_low_space_is_said_once_a_minute},
            {"the_low_space_line_names_free_and_needed_bytes", t_the_low_space_line_names_free_and_needed_bytes},
            {"recovered_space_is_said_once", t_recovered_space_is_said_once},
            {"the_push_mark_counts_the_drain_bound", t_the_push_mark_counts_the_drain_bound})
