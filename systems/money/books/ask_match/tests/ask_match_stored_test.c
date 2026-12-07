#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_match/tests/ask_match_bench.h"

static void spoil_counts(uint32_t count) {
    ask_bench_images images = ask_match_ask_bench_world();
    images.book->n_accounts = count;
    images.book->n_statements = count;
    images.book->n_lines = count;
    images.matches->n_matches = count;
    images.matches->n_members = count;
    images.ledger->n_entries = count;
    images.invoices->n_records = count;
    images.bank->n_requests = count;
    images.venue->people.n_people = count;
}

static bool world(uint32_t count) {
    if (!ask_match_ask_bench_start()) return false;
    spoil_counts(count);
    return true;
}

static void t_counts_past_the_caps_are_read_as_full(ctest_t *test) {
    books_match request = ask_bench_match_of(0, 4);
    books_match_member members[4] = {
        ask_bench_member(BOOKS_MEMBER_LINE, BOOKS_LINES_MAX, 0), ask_bench_member(BOOKS_MEMBER_CASH, 6144, 0),
        ask_bench_member(BOOKS_MEMBER_INVOICE, 8192, 0), ask_bench_member(BOOKS_MEMBER_REQUEST, 2048, 0)};
    CHECK(test, world(UINT32_MAX));
    CHECK(test, ask_bench_sends_match("{\"line_ids\":[16384],\"cash_ids\":[6144],\"invoice_ids\":[8192],"
                                      "\"request_ids\":[2048]}",
                                      &request, members, 4));
    CHECK(test, ask_bench_sends_unmatch("{\"match_id\":16384,\"why\":\"x\"}", BOOKS_MATCHES_MAX, "x"));
    CHECK(test, ask_bench_sends_void("{\"statement_id\":1024,\"void_reason\":\"other\"}", BOOKS_STATEMENTS_MAX,
                                     BOOKS_VOID_STATEMENT, BOOKS_VOID_OTHER));
    CHECK(test, world(0x80000000u));
    CHECK(test, ask_bench_sends_void("{\"line_id\":16384,\"void_reason\":\"other\"}", BOOKS_LINES_MAX, BOOKS_VOID_LINE,
                                     BOOKS_VOID_OTHER));
}

static void t_counts_below_an_id_refuse_it(ctest_t *test) {
    CHECK(test, world(3));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[4]}", "line_ids: no line 4."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[3],\"cash_ids\":[4]}", "cash_ids: no cash entry 4."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_UNMATCH, "{\"match_id\":4,\"why\":\"x\"}", "match_id: no match 4."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_VOID, "{\"statement_id\":4,\"void_reason\":\"other\"}",
                                  "statement_id: no statement 4."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_SUGGEST, "{\"account\":\"4\"}",
                                  "account: give an account label or id from accounts."));
    CHECK(test, world(0));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1]}", "line_ids: no line 1."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1],\"payee\":1}",
                                  "payee: give a person id or email from people."));
}

static void t_a_stored_label_past_its_room_is_not_matched(ctest_t *test) {
    ask_bench_images images;
    CHECK(test, world(1));
    ask_bench_account(1, "bank-main");
    images = ask_match_ask_bench_world();
    images.book->accounts[0].label_len = UINT8_MAX;
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_APPLY, "{\"month\":\"2026-11\",\"account\":\"bank-main\"}",
                                  "account: give an account label or id from accounts."));
    CHECK(test, ask_bench_sends_apply("{\"month\":\"2026-11\",\"account\":\"1\"}", ASK_BENCH_NOVEMBER, 1));
}

static void t_a_request_linked_to_too_many_invoices_fills_the_match(ctest_t *test) {
    CHECK(test, world(UINT32_MAX));
    for (uint32_t invoice = 1; invoice <= BOOKS_MATCH_MEMBERS_MAX; invoice++) ask_bench_link(invoice, 2);
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"cash_ids\":[1],\"request_ids\":[2]}",
                                  "line_ids: a match holds at most 32 items."));
    ask_bench_link(BOOKS_MATCH_MEMBERS_MAX, 1);
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"cash_ids\":[1],\"request_ids\":[1,2]}",
                                  "line_ids: a match holds at most 32 items."));
}

CTEST_SUITE("ask_match_stored", {"counts_past_the_caps_are_read_as_full", t_counts_past_the_caps_are_read_as_full},
            {"counts_below_an_id_refuse_it", t_counts_below_an_id_refuse_it},
            {"a_stored_label_past_its_room_is_not_matched", t_a_stored_label_past_its_room_is_not_matched},
            {"a_request_linked_to_too_many_invoices_fills_the_match",
             t_a_request_linked_to_too_many_invoices_fills_the_match})
