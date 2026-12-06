#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum { OLD_KINDS = 4, MONTH = 20788 };

typedef struct old_kind {
    uint16_t kind;
    uint32_t number;
} old_kind;

static const old_kind old_kinds[OLD_KINDS] = {
    {NOTIFY_KIND_INVOICE_UNPAID, 31},
    {NOTIFY_KIND_CARD_GAP, BENCH_NIGHT},
    {NOTIFY_KIND_PAYMENT_OVERDUE, 4},
    {NOTIFY_KIND_ADAPTER_FAILING, 1},
};

static alerts_list live;
static alerts_list before;

static bool live_history(void) {
    bench_mark noted = {.notification = 2, .person = BENCH_PERSON, .note = "paid in the app"};
    bench_mark plain = {.notification = 4, .person = BENCH_PERSON};
    bench_mark unknown = {.notification = 9, .person = BENCH_PERSON};
    if (!alerts_bench_open()) return false;
    for (uint32_t place = 0; place < OLD_KINDS; place++) {
        bench_raise spec = alerts_bench_spec(old_kinds[place].kind, old_kinds[place].number);
        if (alerts_bench_raise(&spec, true) != EVTEST_OK) return false;
    }
    if (alerts_bench_mark(&noted, true) != EVTEST_OK || alerts_bench_mark(&plain, true) != EVTEST_OK) return false;
    return alerts_bench_mark(&unknown, true) == EVTEST_OK;
}

static bool stored_history(void) {
    bench_mark noted = {.notification = 2, .person = BENCH_PERSON, .note = "paid in the app"};
    bench_mark plain = {.notification = 4, .person = BENCH_PERSON};
    if (!alerts_bench_open()) return false;
    for (uint32_t place = 0; place < OLD_KINDS; place++) {
        bench_raise spec = alerts_bench_spec(old_kinds[place].kind, old_kinds[place].number);
        if (alerts_bench_fold_opened(&spec, alerts_bench_now_us()) != EVTEST_OK) return false;
    }
    if (alerts_bench_fold_done(&noted, alerts_bench_later_us()) != EVTEST_OK) return false;
    if (alerts_bench_fold_done(&plain, alerts_bench_later_us()) != EVTEST_OK) return false;
    return alerts_bench_fold_refused(9, NOTIFY_REQUEST_MARK_DONE, NOTIFY_REJECT_UNKNOWN) == EVTEST_OK;
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, live_history());
    before = *alerts_bench_list();
    CHECK_EQ_I64(test, evtest_kit_refold(alerts_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, alerts_bench_list(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, alerts_bench_list()->n_refused, 1);
    CHECK_EQ_U64(test, alerts_bench_list()->n_open, 2);
}

static void t_replaying_the_log_twice_keeps_the_list(ctest_t *test) {
    CHECK(test, live_history());
    CHECK_EQ_I64(test, evtest_kit_refold(alerts_bench_kit()), EVTEST_OK);
    before = *alerts_bench_list();
    CHECK_EQ_I64(test, evtest_kit_refold(alerts_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, alerts_bench_list(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), OLD_KINDS);
    CHECK(test, alerts_note(alerts_bench_list(), 2).len == strlen("paid in the app"));
}

static void t_a_stored_log_replays_into_the_list_the_live_run_builds(ctest_t *test) {
    CHECK(test, live_history());
    live = *alerts_bench_list();
    CHECK(test, stored_history());
    CHECK_EQ_MEM(test, alerts_bench_list(), sizeof live, &live, sizeof live);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), OLD_KINDS);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), OLD_KINDS - 2u);
    CHECK_EQ_U64(test, alerts_bench_list()->n_refused, 1);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 0);
}

static void t_stored_records_keep_their_ids_words_and_titles(ctest_t *test) {
    CHECK(test, stored_history());
    for (uint32_t place = 0; place < OLD_KINDS; place++) {
        const alerts_record *record = alerts_get(alerts_bench_list(), place + 1u);
        uint8_t subject[NOTIFY_SUBJECT_BYTES];
        alerts_bench_subject(subject, old_kinds[place].number);
        CHECK(test, record != NULL && record->kind == old_kinds[place].kind);
        CHECK(test, alerts_kind_words(old_kinds[place].kind).len > 0u);
        CHECK_EQ_U64(test, alerts_title(record).len, 24);
        CHECK(test, alerts_raised(alerts_bench_list(), old_kinds[place].kind, subject));
    }
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->state, ALERTS_STATE_DONE);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->done_by, BENCH_PERSON);
}

static void t_after_a_stored_log_new_kinds_get_next_ids_old_pairs_stay(ctest_t *test) {
    CHECK(test, stored_history());
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_MONTH_OPEN, MONTH), OLD_KINDS + 1);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_SCHEDULE_UNAPPROVED, MONTH), OLD_KINDS + 2);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_MONTH_OPEN, MONTH), 0);
    for (uint32_t place = 0; place < OLD_KINDS; place++) {
        CHECK_EQ_U64(test, alerts_bench_record(old_kinds[place].kind, old_kinds[place].number), 0);
    }
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), OLD_KINDS + 2u);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), OLD_KINDS);
}

static void t_a_refused_step_leaves_the_list_as_it_was(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, 31);
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON, .note = "x"};
    CHECK(test, alerts_bench_open());
    alerts_bench_refusing(true);
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, true), EVTEST_REFUSED);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 0);
    alerts_bench_refusing(false);
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 1);
    alerts_bench_refusing(true);
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_REFUSED);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->state, ALERTS_STATE_OPEN);
    CHECK_EQ_U64(test, alerts_bench_list()->note_used, 0);
    alerts_bench_refusing(false);
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->state, ALERTS_STATE_DONE);
}

static void t_two_raises_in_one_log_get_consecutive_ids(ctest_t *test) {
    CHECK(test, live_history());
    for (uint32_t place = 0; place < OLD_KINDS; place++) {
        CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), place + 1u)->kind, old_kinds[place].kind);
    }
}

CTEST_SUITE("alerts_replay",
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"replaying_the_log_twice_keeps_the_list", t_replaying_the_log_twice_keeps_the_list},
            {"a_stored_log_replays_into_the_list_the_live_run_builds",
             t_a_stored_log_replays_into_the_list_the_live_run_builds},
            {"stored_records_keep_their_ids_words_and_titles", t_stored_records_keep_their_ids_words_and_titles},
            {"after_a_stored_log_new_kinds_get_next_ids_old_pairs_stay",
             t_after_a_stored_log_new_kinds_get_next_ids_old_pairs_stay},
            {"a_refused_step_leaves_the_list_as_it_was", t_a_refused_step_leaves_the_list_as_it_was},
            {"two_raises_in_one_log_get_consecutive_ids", t_two_raises_in_one_log_get_consecutive_ids})
