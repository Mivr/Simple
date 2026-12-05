#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

static bool direct_text_starts(const bank_answered_card *answered, int64_t time_us, const char *prefix) {
    static card_book book;
    card_direct given = {.tail = "", .tail_bytes = 0, .time_us = time_us};
    core_str_t text;
    bool is_error = true;
    card_direct_run(answered, &given, &book);
    if (book.commits != 1u || !card_render_payload(book.bytes, book.reserved_bytes, &text, &is_error)) return false;
    return !is_error && text.len >= strlen(prefix) && memcmp(text.ptr, prefix, strlen(prefix)) == 0;
}

static void t_the_head_time_decides_which_night_is_not_started(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-29");
    CHECK(test, card_story_week());
    CHECK(test, direct_text_starts(&answered, card_local("2026-11-29", 11, 59) * 1000000, "Night 2026-11-29 (Sunday): not started.\n"));
    CHECK(test, direct_text_starts(&answered, card_local("2026-11-29", 12, 0) * 1000000, "Night 2026-11-29 (Sunday): not final"));
}

static void t_an_unknown_head_time_counts_as_the_first_night_of_1970(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-29");
    CHECK(test, card_story_week());
    CHECK(test, direct_text_starts(&answered, INT64_MIN, "Night 2026-11-29 (Sunday): not started.\n"));
}

static void t_a_head_time_at_the_end_of_time_starts_every_night(ctest_t *test) {
    bank_answered_card answered = card_night("2026-12-02");
    CHECK(test, card_story_week());
    CHECK(test, card_sale(90, card_local("2026-12-02", 20, 0), 100));
    CHECK(test, direct_text_starts(&answered, INT64_MAX, "Night 2026-12-02 (Wednesday): not final"));
}

static void t_a_night_after_the_head_time_with_no_record_is_not_started(ctest_t *test) {
    bank_answered_card answered = card_night("2026-12-02");
    CHECK(test, card_story_week());
    CHECK(test, direct_text_starts(&answered, card_local("2026-11-30", 14, 30) * 1000000, "Night 2026-12-02 (Wednesday): not started.\n"));
    CHECK(test, direct_text_starts(&answered, card_local("2026-12-03", 14, 30) * 1000000,
                                   "Night 2026-12-02 (Wednesday): no card payments on either side.\n"));
}

static void t_an_offset_past_the_unmatched_payments_lists_none(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-29");
    static card_book book;
    card_direct given = {.tail = "", .tail_bytes = 0, .time_us = card_local("2026-11-30", 14, 30) * 1000000};
    core_str_t text;
    bool is_error = true;
    CHECK(test, card_story_week());
    answered.offset = UINT32_MAX;
    card_direct_run(&answered, &given, &book);
    CHECK(test, card_render_payload(book.bytes, book.reserved_bytes, &text, &is_error));
    CHECK(test, card_has_bytes("Viva payments without a receipt: 1, 22.00 EUR.\n", 47));
    CHECK(test, !card_has_bytes(" terminal 7001 payment ", 23));
    CHECK(test, !card_has_bytes(" more not shown;", 16));
}

CTEST_SUITE("view_card_clock",
            {"the_head_time_decides_which_night_is_not_started", t_the_head_time_decides_which_night_is_not_started},
            {"an_unknown_head_time_counts_as_the_first_night_of_1970", t_an_unknown_head_time_counts_as_the_first_night_of_1970},
            {"a_head_time_at_the_end_of_time_starts_every_night", t_a_head_time_at_the_end_of_time_starts_every_night},
            {"a_night_after_the_head_time_with_no_record_is_not_started", t_a_night_after_the_head_time_with_no_record_is_not_started},
            {"an_offset_past_the_unmatched_payments_lists_none", t_an_offset_past_the_unmatched_payments_lists_none})
