#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

enum { NIGHT = SCENE_NIGHT, POOL_FILL_ENTRIES = 1310, FULL_ENTRY_TEXT = 800 };

static money_ledger_shared_ledger book;
static char text[LEDGER_SHARED_NOTE_MAX + 1];
static char other[LEDGER_SHARED_NOTE_MAX + 1];

static const char *repeated(const char *unit, size_t times) {
    size_t length = strlen(unit);
    memset(text, 0, sizeof text);
    for (size_t round = 0; round < times; round++) memcpy(&text[round * length], unit, length);
    return text;
}

static void deliver_entry(uint16_t counterparty_bytes, uint16_t note_bytes, const char *tail, uint32_t tail_bytes) {
    money_ledger_entry_added fixed = {.entry = book.n_entries + 1u, .night = NIGHT, .amount_cents = 100,
                                      .recorded_by = SCENE_PERSON, .direction = LEDGER_SHARED_IN,
                                      .kind = LEDGER_SHARED_KIND_INCOME, .category = LEDGER_SHARED_CATEGORY_OPERATIONS,
                                      .counterparty_bytes = counterparty_bytes, .note_bytes = note_bytes};
    ledger_scene_fact *fact = ledger_scene_bare_fact(MONEY_LEDGER_ENTRY_ADDED, &fixed, sizeof fixed);
    if (tail_bytes > 0) ledger_scene_set_tail(fact, tail, tail_bytes);
    ledger_scene_deliver(&book, SCENE_TIME_US, fact);
}

static void t_a_768_byte_cyrillic_note_round_trips(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 500, NIGHT);
    ledger_scene_reset(&book);
    given.note = repeated("\xd0\xb6", 384);
    CHECK_EQ_U64(test, strlen(given.note), LEDGER_SHARED_NOTE_MAX);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_note(&book, 1), given.note));
    CHECK_EQ_U64(test, money_ledger_shared_note_len(&book, 1), LEDGER_SHARED_NOTE_MAX);
    CHECK(test, money_ledger_shared_note_complete(&book, 1));
}

static void t_cyrillic_counterparty_and_reason_round_trip_at_their_limits(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 500, NIGHT);
    ledger_scene_reset(&book);
    given.counterparty = repeated("\xd0\xb6", 16);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_counterparty(&book, 1), text));
    strcpy(other, repeated("\xd0\xb1", 26));
    CHECK_EQ_U64(test, strlen(other), LEDGER_SHARED_REASON_MAX);
    CHECK_EQ_U64(test, ledger_scene_void(&book, 1, other), 1);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_void_reason(&book, 1), other));
}

static void t_a_count_note_of_768_bytes_is_kept(ctest_t *test) {
    ledger_scene_count given = ledger_scene_count_given(NIGHT, 100);
    ledger_scene_reset(&book);
    given.note = repeated("x", LEDGER_SHARED_NOTE_MAX);
    CHECK_EQ_U64(test, ledger_scene_record(&book, &given), 1);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_count_note(&book, 1), text));
    CHECK_EQ_U64(test, money_ledger_shared_count_of(&book, 1)->note_len, LEDGER_SHARED_NOTE_MAX);
    CHECK(test, money_ledger_shared_count_note_complete(&book, 1));
}

static void t_a_fact_that_says_the_text_is_missing_keeps_the_rest(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 500, NIGHT);
    ledger_scene_count counted = ledger_scene_count_given(NIGHT, 100);
    ledger_scene_reset(&book);
    given.text_missing = 1;
    counted.text_missing = 1;
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    CHECK_EQ_U64(test, ledger_scene_record(&book, &counted), 1);
    CHECK(test, money_ledger_shared_note_missing(&book, 1));
    CHECK(test, !money_ledger_shared_note_complete(&book, 1));
    CHECK_EQ_U64(test, money_ledger_shared_note(&book, 1).len, 0);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_counterparty(&book, 1), "Lemon Stall"));
    CHECK(test, money_ledger_shared_count_note_missing(&book, 1));
    CHECK_EQ_U64(test, money_ledger_shared_count_of(&book, 1)->text_missing, 1);
    CHECK_EQ_U64(test, book.n_texts_refused, 0);
}

static void t_a_tail_that_is_not_its_two_lengths_is_refused_the_entry_stays(ctest_t *test) {
    ledger_scene_reset(&book);
    deliver_entry(4, 5, "abcdefg", 7);
    deliver_entry(4, 5, "abcdefghij", 10);
    CHECK_EQ_U64(test, book.n_entries, 2);
    CHECK_EQ_U64(test, book.n_texts_refused, 2);
    CHECK_EQ_U64(test, book.entry_text[0].state, LEDGER_SHARED_TEXT_NOT_HELD);
    CHECK(test, money_ledger_shared_note_missing(&book, 1));
    CHECK_EQ_U64(test, money_ledger_shared_counterparty(&book, 1).len, 0);
    CHECK_EQ_U64(test, book.entry_text[1].state, LEDGER_SHARED_TEXT_NOT_HELD);
    CHECK_EQ_U64(test, book.pool_used, 0);
}

static void t_a_length_past_its_limit_is_refused_and_the_entry_stays(ctest_t *test) {
    ledger_scene_reset(&book);
    deliver_entry(LEDGER_SHARED_COUNTERPARTY_MAX + 1, 0, repeated("a", LEDGER_SHARED_COUNTERPARTY_MAX + 1),
                  LEDGER_SHARED_COUNTERPARTY_MAX + 1u);
    deliver_entry(0, LEDGER_SHARED_NOTE_MAX + 1, repeated("b", LEDGER_SHARED_NOTE_MAX + 1), LEDGER_SHARED_NOTE_MAX + 1u);
    CHECK_EQ_U64(test, book.n_entries, 2);
    CHECK_EQ_U64(test, book.n_texts_refused, 2);
    CHECK_EQ_U64(test, book.pool_used, 0);
}

static void t_the_last_pool_byte_is_used_and_one_more_is_refused(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 100, NIGHT);
    money_ledger_shared_space space;
    ledger_scene_reset(&book);
    given.counterparty = repeated("c", LEDGER_SHARED_COUNTERPARTY_MAX);
    memset(other, 'n', LEDGER_SHARED_NOTE_MAX);
    given.note = other;
    for (uint32_t index = 0; index < POOL_FILL_ENTRIES; index++) CHECK_EQ_U64(test, ledger_scene_add(&book, &given), index + 1u);
    CHECK_EQ_U64(test, book.pool_used, POOL_FILL_ENTRIES * FULL_ENTRY_TEXT);
    deliver_entry(0, 576, repeated("z", 576), 576);
    CHECK_EQ_U64(test, book.pool_used, LEDGER_SHARED_TEXT_POOL);
    CHECK(test, money_ledger_shared_space_of(&book, &space));
    CHECK_EQ_U64(test, space.text_free, 0);
    deliver_entry(0, 1, "q", 1);
    CHECK_EQ_U64(test, book.n_entries, POOL_FILL_ENTRIES + 2u);
    CHECK_EQ_U64(test, book.n_texts_refused, 1);
    CHECK(test, money_ledger_shared_note_missing(&book, POOL_FILL_ENTRIES + 2u));
}

static void t_a_void_reason_of_the_wrong_length_is_refused_and_the_void_stays(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 100, NIGHT);
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 2);
    CHECK_EQ_U64(test, ledger_scene_void(&book, 1, ""), 1);
    CHECK_EQ_U64(test, ledger_scene_void(&book, 2, repeated("r", LEDGER_SHARED_REASON_MAX + 1)), 2);
    CHECK_EQ_U64(test, book.n_texts_refused, 2);
    CHECK_EQ_U64(test, money_ledger_shared_void_reason(&book, 1).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_void_reason(&book, 2).len, 0);
}

static void t_texts_of_unknown_numbers_are_empty(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, money_ledger_shared_counterparty(&book, 0).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_note(&book, 1).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_note(&book, UINT32_MAX).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_count_note(&book, 1).len, 0);
    CHECK(test, !money_ledger_shared_note_missing(&book, 1));
    CHECK(test, !money_ledger_shared_count_note_missing(&book, 0));
    CHECK_EQ_U64(test, money_ledger_shared_note_len(&book, 5), 0);
    CHECK_EQ_U64(test, money_ledger_shared_void_reason(&book, 1).len, 0);
}

CTEST_SUITE("ledger_text",
    {"a_768_byte_cyrillic_note_round_trips", t_a_768_byte_cyrillic_note_round_trips},
    {"cyrillic_counterparty_and_reason_round_trip_at_their_limits",
     t_cyrillic_counterparty_and_reason_round_trip_at_their_limits},
    {"a_count_note_of_768_bytes_is_kept", t_a_count_note_of_768_bytes_is_kept},
    {"a_fact_that_says_the_text_is_missing_keeps_the_rest", t_a_fact_that_says_the_text_is_missing_keeps_the_rest},
    {"a_tail_that_is_not_its_two_lengths_is_refused_the_entry_stays",
     t_a_tail_that_is_not_its_two_lengths_is_refused_the_entry_stays},
    {"a_length_past_its_limit_is_refused_and_the_entry_stays", t_a_length_past_its_limit_is_refused_and_the_entry_stays},
    {"the_last_pool_byte_is_used_and_one_more_is_refused", t_the_last_pool_byte_is_used_and_one_more_is_refused},
    {"a_void_reason_of_the_wrong_length_is_refused_and_the_void_stays",
     t_a_void_reason_of_the_wrong_length_is_refused_and_the_void_stays},
    {"texts_of_unknown_numbers_are_empty", t_texts_of_unknown_numbers_are_empty})
