#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

static const char not_available[] = "the bank tools are not available.\n";

static bool direct_says(const bank_answered_card *answered, const card_direct *given, const char *expected, bool error) {
    static card_book book;
    core_str_t text;
    bool is_error = false;
    card_direct_run(answered, given, &book);
    if (book.reserves != 1u || book.commits != 1u || book.reserved_kind != BANK_CALL_REPLY) return false;
    if (!card_render_payload(book.bytes, book.reserved_bytes, &text, &is_error)) return false;
    return is_error == error && text.len == strlen(expected) && memcmp(text.ptr, expected, text.len) == 0;
}

static card_direct plain(void);

static bool direct_broken(const bank_answered_card *answered) {
    card_direct given = plain();
    return direct_says(answered, &given, not_available, true);
}

static card_direct plain(void) {
    card_direct given = {.tail = "", .tail_bytes = 0, .time_us = (int64_t)1800000000 * 1000000};
    return given;
}

static void t_a_tool_the_ask_never_gives_is_not_available(ctest_t *test) {
    CHECK(test, card_open());
    for (uint16_t tool = 2; tool <= CALL_TOOL_MAX; tool++) {
        bank_answered_card answered = card_night("2026-11-20");
        answered.call.ticket.tool = tool;
        CHECK(test, card_broken_reply(&answered, "", false));
    }
}

static void t_an_outcome_other_than_a_read_or_a_text_is_not_available(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    CHECK(test, card_open());
    for (uint8_t outcome = 0; outcome <= 9; outcome++) {
        if (outcome == BANK_OUTCOME_READ || outcome == BANK_OUTCOME_BAD_ARGUMENTS || outcome == BANK_OUTCOME_BROKEN) continue;
        answered.outcome = outcome;
        CHECK(test, direct_broken(&answered));
    }
    answered.outcome = BANK_OUTCOME_DONE;
    CHECK(test, card_broken_reply(&answered, "", false));
    answered.outcome = BANK_OUTCOME_REFUSED;
    CHECK(test, card_broken_reply(&answered, "", false));
}

static void t_a_text_outcome_without_a_text_is_not_available(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    CHECK(test, card_open());
    answered.outcome = BANK_OUTCOME_BAD_ARGUMENTS;
    CHECK(test, card_broken_reply(&answered, "", false));
    answered.outcome = BANK_OUTCOME_BROKEN;
    CHECK(test, card_broken_reply(&answered, "", false));
}

static void t_a_read_with_a_text_is_not_available(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    CHECK(test, card_open());
    CHECK(test, card_broken_reply(&answered, "x", false));
}

static void t_a_text_not_as_long_as_its_length_is_not_available(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    card_direct given = plain();
    CHECK(test, card_open());
    answered.outcome = BANK_OUTCOME_BAD_ARGUMENTS;
    answered.text_bytes = 5;
    given.tail = "abc";
    given.tail_bytes = 3;
    CHECK(test, direct_says(&answered, &given, not_available, true));
    answered.text_bytes = 3;
    CHECK(test, direct_says(&answered, &given, "abc\n", true));
}

static void t_a_missing_book_or_scratch_is_not_available(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    card_direct given = plain();
    CHECK(test, card_open());
    CHECK(test, direct_says(&answered, &given, "Night 2026-11-20 (Friday): no card payments on either side.\n", false));
    given.without_scratch = true;
    CHECK(test, direct_says(&answered, &given, not_available, true));
    given = plain();
    given.without_bank = true;
    CHECK(test, direct_says(&answered, &given, not_available, true));
    given = plain();
    given.without_sales = true;
    CHECK(test, direct_says(&answered, &given, not_available, true));
    given = plain();
    given.without_wallet = true;
    CHECK(test, direct_says(&answered, &given, not_available, true));
}

static void t_a_card_query_the_ask_never_gives_is_not_available(ctest_t *test) {
    bank_answered_card inverted = card_range("2026-11-20", "2026-11-19");
    bank_answered_card too_long = card_range("2026-09-29", "2026-11-30");
    bank_answered_card before_2000 = card_range("1999-12-31", "2000-01-02");
    bank_answered_card night_before = card_night("2026-11-20");
    CHECK(test, card_open());
    CHECK(test, card_broken_reply(&inverted, "", false));
    CHECK(test, card_broken_reply(&too_long, "", false));
    before_2000.from_day = BANK_DAY_MIN - 1;
    CHECK(test, card_broken_reply(&before_2000, "", false));
    night_before.night = BANK_DAY_MIN - 1;
    CHECK(test, card_broken_reply(&night_before, "", false));
    night_before.night = BANK_DAY_MAX + 1;
    CHECK(test, direct_broken(&night_before));
    night_before.night = -5;
    CHECK(test, direct_broken(&night_before));
}

static void t_a_wallet_query_the_ask_never_gives_is_not_available(ctest_t *test) {
    bank_answered_card inverted = card_wallet_query(false, "2026-11-20", "2026-11-19");
    bank_answered_card dates = card_wallet_query(false, NULL, NULL);
    bank_answered_card archived = card_wallet_query(false, NULL, NULL);
    CHECK(test, card_story_wallet());
    CHECK(test, card_broken_reply(&inverted, "", false));
    dates.dates_given = 4;
    CHECK(test, direct_broken(&dates));
    archived.include_archived = 2;
    CHECK(test, direct_broken(&archived));
    archived.include_archived = 1;
    archived.to_day = BANK_DAY_MAX + 1;
    CHECK(test, direct_broken(&archived));
}

CTEST_SUITE("view_card_broken",
            {"a_tool_the_ask_never_gives_is_not_available", t_a_tool_the_ask_never_gives_is_not_available},
            {"an_outcome_other_than_a_read_or_a_text_is_not_available", t_an_outcome_other_than_a_read_or_a_text_is_not_available},
            {"a_text_outcome_without_a_text_is_not_available", t_a_text_outcome_without_a_text_is_not_available},
            {"a_read_with_a_text_is_not_available", t_a_read_with_a_text_is_not_available},
            {"a_text_not_as_long_as_its_length_is_not_available", t_a_text_not_as_long_as_its_length_is_not_available},
            {"a_missing_book_or_scratch_is_not_available", t_a_missing_book_or_scratch_is_not_available},
            {"a_card_query_the_ask_never_gives_is_not_available", t_a_card_query_the_ask_never_gives_is_not_available},
            {"a_wallet_query_the_ask_never_gives_is_not_available", t_a_wallet_query_the_ask_never_gives_is_not_available})
