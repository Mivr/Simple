#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];

static uint16_t bit(uint8_t field) {
    return (uint16_t)(1u << (field - 1u));
}

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
}

static uint32_t read_with(uint32_t seed, const invfx_words_t *words, const invoices_reading_t *values) {
    uint32_t made = invfx_add(&g_world, seed);
    invoices_reading_t reading = *values;
    reading.invoice = made;
    if (made == 0 || !invfx_read(&g_world, &reading, words)) return 0;
    return made;
}

static uint32_t problems(uint32_t invoice) {
    return invoices_problems(&g_world.slice, &g_world.texts, invoice);
}

static uint16_t check_fields(uint32_t invoice) {
    return invoices_check_fields(&g_world.slice, &g_world.texts, invoice);
}

static void t_the_lowest_other_twin_is_found(ctest_t *test) {
    invfx_words_t words = invfx_words(), other = invfx_words();
    invoices_reading_t values = invfx_reading(0, invfx_today(), 0);
    reset();
    other.eik = invfx_eik_other;
    CHECK_EQ_U64(test, read_with(1, &other, &values), 1);
    CHECK_EQ_U64(test, read_with(2, &words, &values), 2);
    CHECK_EQ_U64(test, read_with(3, &words, &values), 3);
    CHECK_EQ_U64(test, read_with(4, &words, &values), 4);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 1), 0);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 2), 3);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 3), 2);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 4), 2);
    CHECK_EQ_U64(test, problems(4) & INVOICES_PROBLEM_TWIN, INVOICES_PROBLEM_TWIN);
    CHECK_EQ_U64(test, problems(1) & INVOICES_PROBLEM_TWIN, 0);
}

static void t_a_twin_needs_a_read_record_with_the_same_number(ctest_t *test) {
    invfx_words_t words = invfx_words(), renumbered = invfx_words(), unnumbered = invfx_words();
    invoices_reading_t values = invfx_reading(0, invfx_today(), 0);
    invoices_mark_t verdict = invfx_mark(2, 3);
    reset();
    renumbered.number = "0000004712";
    unnumbered.number = NULL;
    CHECK_EQ_U64(test, read_with(1, &words, &values), 1);
    CHECK_EQ_U64(test, read_with(2, &words, &values), 2);
    CHECK_EQ_U64(test, read_with(3, &renumbered, &values), 3);
    CHECK_EQ_U64(test, read_with(4, &unnumbered, &values), 4);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 1), 2);
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_MARK, &verdict, sizeof verdict, g_out), g_out,
                               INVOICES_MARKED));
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 1), 0);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 2), 0);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 3), 0);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, &g_world.texts, 4), 0);
    CHECK_EQ_U64(test, invoices_twin(NULL, &g_world.texts, 1), 0);
    CHECK_EQ_U64(test, invoices_twin(&g_world.slice, NULL, 1), 0);
}

static void t_check_fields_are_the_review_and_the_missing_key_fields(ctest_t *test) {
    invfx_words_t words = invfx_words(), bare = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    invoices_reading_t values = invfx_reading(0, invfx_today(), 0), empty = invfx_reading(0, 0, 0);
    reset();
    values.review = bit(INVOICES_FIELD_VAT);
    empty.gross_cents = 0, empty.currency = 0;
    CHECK_EQ_U64(test, read_with(1, &words, &values), 1);
    CHECK_EQ_U64(test, check_fields(1), bit(INVOICES_FIELD_VAT));
    CHECK_EQ_U64(test, read_with(2, &bare, &empty), 2);
    CHECK_EQ_U64(test, check_fields(2), INVOICES_MASK_KEY | bit(INVOICES_FIELD_IBAN));
    empty.method = INVOICES_METHOD_CASH;
    CHECK_EQ_U64(test, read_with(3, &bare, &empty), 3);
    CHECK_EQ_U64(test, check_fields(3), INVOICES_MASK_KEY);
    CHECK_EQ_U64(test, invfx_add(&g_world, 4), 4);
    CHECK_EQ_U64(test, check_fields(4), 0);
    CHECK_EQ_U64(test, invoices_check_fields(&g_world.slice, NULL, 1), 0);
}

static void t_failing_codes_are_problems(ctest_t *test) {
    invfx_words_t words = invfx_words(), wrong = invfx_words();
    invoices_reading_t values = invfx_reading(0, invfx_today(), 0);
    reset();
    wrong.eik = "204123455";
    wrong.iban = "BG31XMPL96611012345679";
    wrong.number = "0000000001";
    CHECK_EQ_U64(test, read_with(1, &words, &values), 1);
    CHECK_EQ_U64(test, problems(1), 0);
    CHECK_EQ_U64(test, read_with(2, &wrong, &values), 2);
    CHECK_EQ_U64(test, problems(2), INVOICES_PROBLEM_EIK_CHECK | INVOICES_PROBLEM_IBAN_CHECK);
}

static void t_totals_review_and_missing_fields_are_problems(ctest_t *test) {
    invfx_words_t words = invfx_words(), bare = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    invoices_reading_t values = invfx_reading(0, invfx_today(), 0);
    reset();
    values.gross_cents = INVFX_GROSS + 3;
    words.number = "0000000002";
    CHECK_EQ_U64(test, read_with(1, &words, &values), 1);
    CHECK_EQ_U64(test, problems(1), INVOICES_PROBLEM_TOTALS);
    values.gross_cents = INVFX_GROSS - 2;
    words.number = "0000000003";
    CHECK_EQ_U64(test, read_with(2, &words, &values), 2);
    CHECK_EQ_U64(test, problems(2), 0);
    values.gross_cents = INVFX_GROSS;
    values.review = bit(INVOICES_FIELD_NET);
    words.number = "0000000004";
    CHECK_EQ_U64(test, read_with(3, &words, &values), 3);
    CHECK_EQ_U64(test, problems(3), INVOICES_PROBLEM_REVIEW);
    values = invfx_reading(0, 0, 0);
    values.method = INVOICES_METHOD_CASH;
    CHECK_EQ_U64(test, read_with(4, &bare, &values), 4);
    CHECK_EQ_U64(test, problems(4), INVOICES_PROBLEM_MISSING);
}

static void t_incomplete_texts_unreadable_and_other_states(ctest_t *test) {
    invoices_reading_t values = invfx_reading(1, invfx_today(), 0), unreadable;
    invfx_words_t words = invfx_words();
    reset();
    CHECK_EQ_U64(test, invfx_add(&g_world, 1), 1);
    values = invfx_worded(&values, &words);
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_PUT_READING, &values, sizeof values, g_out), g_out,
                               INVOICES_READING_SET));
    CHECK_EQ_U64(test, problems(1) & INVOICES_PROBLEM_INCOMPLETE, INVOICES_PROBLEM_INCOMPLETE);
    words.eik = NULL, words.iban = NULL, words.bic = NULL;
    CHECK(test, invfx_send_words(&g_world, 1, &words));
    CHECK_EQ_U64(test, problems(1) & INVOICES_PROBLEM_INCOMPLETE, INVOICES_PROBLEM_INCOMPLETE);
    words = invfx_words();
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_EIK, words.eik));
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_IBAN, words.iban));
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_BIC, words.bic));
    CHECK_EQ_U64(test, problems(1), 0);
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    CHECK_EQ_U64(test, problems(2), 0);
    memset(&unreadable, 0, sizeof unreadable);
    unreadable.invoice = 2, unreadable.outcome = INVOICES_UNREADABLE, unreadable.note_len = 2;
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_PUT_READING, &unreadable, sizeof unreadable, g_out),
                               g_out, INVOICES_READING_SET));
    CHECK_EQ_U64(test, problems(2), INVOICES_PROBLEM_UNREADABLE);
    CHECK_EQ_U64(test, problems(3), 0);
    CHECK_EQ_U64(test, invoices_problems(&g_world.slice, NULL, 1), 0);
}

CTEST_SUITE("invoices_review",
    {"the_lowest_other_twin_is_found", t_the_lowest_other_twin_is_found},
    {"a_twin_needs_a_read_record_with_the_same_number", t_a_twin_needs_a_read_record_with_the_same_number},
    {"check_fields_are_the_review_and_the_missing_key_fields",
     t_check_fields_are_the_review_and_the_missing_key_fields},
    {"failing_codes_are_problems", t_failing_codes_are_problems},
    {"totals_review_and_missing_fields_are_problems", t_totals_review_and_missing_fields_are_problems},
    {"incomplete_texts_unreadable_and_other_states", t_incomplete_texts_unreadable_and_other_states})
