#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_close/ask_close.h"
#include "systems/money/books/ask_lines/ask_lines.h"
#include "systems/money/books/ask_match/ask_match.h"

enum { FAMILY_ASKS = 3, ANSWER_ROOM = 8192, OWNER_LINES = 0, OWNER_MATCH = 1, OWNER_CLOSE = 2, OWNER_NONE = 3 };

typedef struct answer_book {
    unsigned char bytes[ANSWER_ROOM];
    uint32_t reserves;
    uint32_t commits;
} answer_book;

static const ev_module *const family[FAMILY_ASKS] = {&ask_lines_module, &ask_match_module, &ask_close_module};
static const char arguments[] = "{}";
static _Alignas(16) unsigned char scratch[sizeof(ask_lines_scratch) + sizeof(ask_close_scratch)];
static answer_book seen;

_Static_assert(sizeof(ask_lines_scratch) >= sizeof(ask_close_scratch), "the room holds every ask's scratch");
_Static_assert(sizeof(ask_lines_scratch) >= sizeof(ask_match_scratch), "the room holds every ask's scratch");

static unsigned char *reserve_answer(ev_out *out, uint16_t kind, uint32_t len) {
    answer_book *held = out->host;
    (void)kind;
    held->reserves++;
    return len <= sizeof held->bytes ? held->bytes : NULL;
}

static void commit_answer(ev_out *out) {
    answer_book *held = out->host;
    held->commits++;
}

static void *scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof scratch;
    return scratch;
}

static bool answers(const ev_module *module, uint16_t tool) {
    call_request call = {.ticket = {.conn = 7, .person = 9, .tool = tool, .caller = CALL_CALLER_PERSON},
                         .address = {.system = 2, .slot = 1}, .args_bytes = sizeof arguments - 1u};
    ev_view view = {.tail = (const unsigned char *)arguments, .tail_bytes = sizeof arguments - 1u};
    ev_out out = {.reserve = reserve_answer, .commit = commit_answer, .host = &seen, .scratch = scratch_of};
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = BOOKS_CALL_ASKED, .seq = 1, .time_us = INT64_MIN};
    unsigned char payload[CALL_REQUEST_BYTES];
    memcpy(payload, &call, sizeof payload);
    memset(&seen, 0, sizeof seen);
    module->handlers[0].handle(&view, &head, payload, &out);
    return seen.commits == 1u && seen.reserves == 1u;
}

static uint8_t owner_of(uint16_t tool) {
    uint8_t owner = OWNER_NONE;
    uint8_t count = 0;
    for (uint8_t ask = 0; ask < FAMILY_ASKS; ask++) {
        if (!answers(family[ask], tool)) continue;
        owner = ask;
        count++;
    }
    return count == 1u ? owner : OWNER_NONE;
}

static uint8_t expected_owner(uint16_t tool) {
    if (tool >= ASK_MATCH_FIRST_TOOL && tool <= ASK_MATCH_LAST_TOOL) return OWNER_MATCH;
    if (tool >= ASK_CLOSE_FIRST_TOOL && tool <= ASK_CLOSE_LAST_TOOL) return OWNER_CLOSE;
    return OWNER_LINES;
}

static void t_the_three_asks_answer_every_books_tool_once(ctest_t *test) {
    uint32_t owned[FAMILY_ASKS] = {0, 0, 0};
    for (uint16_t tool = 0; tool < BOOKS_TOOLS; tool++) {
        uint8_t owner = owner_of(tool);
        CHECK(test, owner == expected_owner(tool));
        if (owner < FAMILY_ASKS) owned[owner]++;
    }
    CHECK(test, owned[OWNER_LINES] == ASK_LINES_TOOLS);
    CHECK(test, owned[OWNER_MATCH] == BOOKS_FAMILY_TOOLS - ASK_LINES_TOOLS);
    CHECK(test, owned[OWNER_CLOSE] == BOOKS_MONTHEND_TOOLS);
}

static void t_a_tool_past_the_table_has_one_answer(ctest_t *test) {
    for (uint16_t tool = BOOKS_TOOLS; tool <= CALL_TOOL_MAX; tool++) {
        CHECK(test, owner_of(tool) == OWNER_LINES);
    }
    CHECK(test, owner_of(CALL_TOOL_MAX + 1u) == OWNER_NONE);
}

static void t_the_month_end_asks_sit_at_the_end_of_the_table(ctest_t *test) {
    CHECK(test, ASK_CLOSE_FIRST_TOOL == ASK_MATCH_LAST_TOOL + 1);
    CHECK(test, ASK_MATCH_FIRST_TOOL == ASK_LINES_TOOLS);
    CHECK(test, ASK_CLOSE_LAST_TOOL + 1 == BOOKS_TOOLS);
}

CTEST_SUITE("ask_close_family",
            {"the_three_asks_answer_every_books_tool_once", t_the_three_asks_answer_every_books_tool_once},
            {"a_tool_past_the_table_has_one_answer", t_a_tool_past_the_table_has_one_answer},
            {"the_month_end_asks_sit_at_the_end_of_the_table", t_the_month_end_asks_sit_at_the_end_of_the_table})
