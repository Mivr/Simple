#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum {
    MONTH = 20788,
    KIND_CASES = 12,
    UNMATCHED_CENTS = 73415,
    SPAN = 0x0D00
};


typedef struct kind_case {
    uint16_t kind;
    const char *words;
    const char *subject_words;
    const char *title;
} kind_case;

static const kind_case kind_cases[KIND_CASES] = {
    {NOTIFY_KIND_PAYMENT_OVERDUE, "payment overdue", "payment request", "Payment request 4 overdue"},
    {NOTIFY_KIND_CARD_GAP, "card income gap", "night", "Card income above receipts"},
    {NOTIFY_KIND_ADAPTER_FAILING, "adapter failing", "adapter", "Adapter 1 failing"},
    {NOTIFY_KIND_INVOICE_UNPAID, "invoice unpaid", "invoice", "Invoice 0000123 not paid"},
    {NOTIFY_KIND_STATEMENT_MISSING, "statement missing", "account", "Statement 255 2026-12"},
    {NOTIFY_KIND_FISCAL_MISSING, "fiscal reports missing", "device", "Fiscal 255 2026-12"},
    {NOTIFY_KIND_UNMATCHED, "unmatched money", "month", "Unmatched money 2026-12"},
    {NOTIFY_KIND_MONTH_OPEN, "month not closed", "month", "Month 2026-12 not closed"},
    {NOTIFY_KIND_CLOSED_CHANGED, "closed month changed", "month", "Closed month 2026-12 changed"},
    {NOTIFY_KIND_LABOUR_FINDING, "labour rule broken", "person", "Labour rule 255 2026-12-28"},
    {NOTIFY_KIND_SCHEDULE_UNAPPROVED, "schedule not approved", "month", "Schedule 2026-12 not approved"},
    {NOTIFY_KIND_COVERAGE, "staffing rule failed", "night", "Staffing 2026-12-31"},
};

static bool is_text(core_str_t text, const char *expected) {
    return text.len == strlen(expected) && (text.len == 0 || memcmp(text.ptr, expected, text.len) == 0);
}

static bool raise_all(void) {
    if (!alerts_bench_open()) return false;
    for (uint32_t place = 0; place < KIND_CASES; place++) {
        bench_raise spec = alerts_bench_spec(kind_cases[place].kind, place + 1u);
        spec.title = kind_cases[place].title;
        spec.night = 0;
        spec.amount = kind_cases[place].kind == NOTIFY_KIND_UNMATCHED ? UNMATCHED_CENTS : 0;
        if (alerts_bench_raise(&spec, true) != EVTEST_OK) return false;
        if (alerts_count(alerts_bench_list()) != place + 1u) return false;
    }
    return true;
}

static void t_each_kind_has_its_words_and_subject_words(ctest_t *test) {
    for (uint32_t place = 0; place < KIND_CASES; place++) {
        const kind_case *wanted = &kind_cases[place];
        CHECK(test, alerts_kind_known(wanted->kind));
        CHECK(test, is_text(alerts_kind_words(wanted->kind), wanted->words));
        CHECK(test, is_text(alerts_subject_words(wanted->kind), wanted->subject_words));
    }
}

static void t_an_unknown_kind_has_no_words(ctest_t *test) {
    CHECK(test, !alerts_kind_known(0x0C03));
    CHECK(test, !alerts_kind_known(0));
    CHECK(test, !alerts_kind_known(NOTIFY_RAISE));
    CHECK(test, !alerts_kind_known(SPAN + 2));
    CHECK_EQ_U64(test, alerts_kind_words(0x0C03).len, 0);
    CHECK(test, alerts_kind_words(0x0C03).ptr == NULL);
    CHECK_EQ_U64(test, alerts_subject_words(0x0C03).len, 0);
    CHECK(test, alerts_subject_words(0x0C03).ptr == NULL);
}

static void t_each_kind_value_is_its_subsystem_base_plus_a_number(ctest_t *test) {
    CHECK_EQ_U64(test, NOTIFY_KIND_STATEMENT_MISSING, 0x1001);
    CHECK_EQ_U64(test, NOTIFY_KIND_FISCAL_MISSING, 0x1002);
    CHECK_EQ_U64(test, NOTIFY_KIND_UNMATCHED, 0x1003);
    CHECK_EQ_U64(test, NOTIFY_KIND_MONTH_OPEN, 0x1004);
    CHECK_EQ_U64(test, NOTIFY_KIND_CLOSED_CHANGED, 0x1005);
    CHECK_EQ_U64(test, NOTIFY_KIND_LABOUR_FINDING, 0x0601);
    CHECK_EQ_U64(test, NOTIFY_KIND_SCHEDULE_UNAPPROVED, 0x0602);
    CHECK_EQ_U64(test, NOTIFY_KIND_COVERAGE, 0x0603);
    CHECK(test, !alerts_kind_known(0x1006));
    CHECK(test, !alerts_kind_known(0x0604));
    CHECK(test, !alerts_kind_known(0x1000));
}

static bool raised_as_cased(uint32_t place) {
    const alerts_record *record = alerts_get(alerts_bench_list(), place + 1u);
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    alerts_bench_subject(subject, place + 1u);
    if (record == NULL || record->kind != kind_cases[place].kind || record->state != ALERTS_STATE_OPEN) return false;
    if (record->raised_utc != BENCH_NOW_S || !is_text(alerts_title(record), kind_cases[place].title)) return false;
    return alerts_raised(alerts_bench_list(), kind_cases[place].kind, subject);
}

static void t_each_kind_is_raised_with_its_fields_and_the_next_id(ctest_t *test) {
    CHECK(test, raise_all());
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), KIND_CASES);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), KIND_CASES);
    for (uint32_t place = 0; place < KIND_CASES; place++) CHECK(test, raised_as_cased(place));
}

static void t_a_repeated_kind_and_subject_is_answered_again_open_or_done(ctest_t *test) {
    bench_mark mark = {.notification = 3, .person = BENCH_PERSON};
    bench_raise spec = alerts_bench_spec(kind_cases[2].kind, 3);
    CHECK(test, raise_all());
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_OK);
    spec.title = kind_cases[2].title;
    spec.night = 0;
    spec.amount = 0;
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, false), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK(test, alerts_bench_opened(0, &spec));
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), KIND_CASES);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 0);
}

static void t_another_month_or_kind_is_a_new_notification(ctest_t *test) {
    CHECK(test, raise_all());
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_MONTH_OPEN, MONTH - 30), KIND_CASES + 1);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_UNMATCHED, MONTH - 30), KIND_CASES + 2);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_COVERAGE, MONTH), KIND_CASES + 3);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_MONTH_OPEN, MONTH - 30), 0);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), KIND_CASES + 3);
}

static void t_the_list_shows_each_kind_newest_first_with_its_words_and_title(ctest_t *test) {
    alerts_filter all = {.show = NOTIFY_SHOW_ALL, .to_day = INT32_MAX};
    uint32_t ids[KIND_CASES + 1];
    alerts_page page = {.ids = ids, .cap = KIND_CASES + 1u};
    CHECK(test, raise_all());
    CHECK(test, alerts_list_page(alerts_bench_list(), &all, &page));
    CHECK_EQ_U64(test, page.written, KIND_CASES);
    CHECK_EQ_U64(test, page.matched, KIND_CASES);
    for (uint32_t place = 0; place < KIND_CASES; place++) {
        const kind_case *wanted = &kind_cases[KIND_CASES - 1u - place];
        const alerts_record *record = alerts_get(alerts_bench_list(), ids[place]);
        CHECK_EQ_U64(test, ids[place], KIND_CASES - place);
        CHECK(test, record != NULL && is_text(alerts_title(record), wanted->title));
        CHECK(test, record != NULL && is_text(alerts_kind_words(record->kind), wanted->words));
        CHECK(test, record != NULL && is_text(alerts_subject_words(record->kind), wanted->subject_words));
    }
}

static void t_each_longest_title_fits_and_is_kept_whole(ctest_t *test) {
    CHECK(test, raise_all());
    for (uint32_t place = 0; place < KIND_CASES; place++) {
        CHECK(test, strlen(kind_cases[place].title) <= NOTIFY_TITLE_MAX);
        CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), place + 1u)->title_bytes, strlen(kind_cases[place].title));
    }
    CHECK_EQ_U64(test, strlen(kind_cases[10].title), 29);
}

static void t_a_title_past_32_bytes_never_reaches_the_handler(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_SCHEDULE_UNAPPROVED, MONTH);
    spec.title = "Schedule 2026-12 not approved yet";
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, false), EVTEST_INVALID);
    CHECK_EQ_U64(test, alerts_bench_count(), 0);
}

CTEST_SUITE("alerts_kinds",
            {"each_kind_has_its_words_and_subject_words", t_each_kind_has_its_words_and_subject_words},
            {"an_unknown_kind_has_no_words", t_an_unknown_kind_has_no_words},
            {"each_kind_value_is_its_subsystem_base_plus_a_number", t_each_kind_value_is_its_subsystem_base_plus_a_number},
            {"each_kind_is_raised_with_its_fields_and_the_next_id", t_each_kind_is_raised_with_its_fields_and_the_next_id},
            {"a_repeated_kind_and_subject_is_answered_again_open_or_done",
             t_a_repeated_kind_and_subject_is_answered_again_open_or_done},
            {"another_month_or_kind_is_a_new_notification", t_another_month_or_kind_is_a_new_notification},
            {"the_list_shows_each_kind_newest_first_with_its_words_and_title",
             t_the_list_shows_each_kind_newest_first_with_its_words_and_title},
            {"each_longest_title_fits_and_is_kept_whole", t_each_longest_title_fits_and_is_kept_whole},
            {"a_title_past_32_bytes_never_reaches_the_handler", t_a_title_past_32_bytes_never_reaches_the_handler})
