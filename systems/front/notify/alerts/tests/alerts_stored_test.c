#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

static alerts_list before;
static alerts_list preset;

static bool preset_with(uint32_t n_records, uint32_t note_used) {
    preset = *alerts_bench_list();
    preset.n_records = n_records;
    preset.note_used = note_used;
    return evtest_kit_preset(alerts_bench_kit(), "notify.list", &preset, sizeof preset) == EVTEST_OK;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    bench_raise more = alerts_bench_spec(NOTIFY_KIND_PAYMENT_OVERDUE, 1);
    bench_mark past = {.notification = NOTIFY_CAP + 1u, .person = BENCH_PERSON, .note = "late"};
    bench_mark huge = {.notification = UINT32_MAX, .person = BENCH_PERSON};
    CHECK(test, alerts_bench_open() && alerts_bench_fill(NOTIFY_CAP));
    before = *alerts_bench_list();
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&more, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&past, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&huge, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 3);
    before.n_ignored += 3u;
    CHECK_EQ_MEM(test, alerts_bench_list(), sizeof before, &before, sizeof before);
}

static void t_a_raise_on_a_stored_count_past_the_limit_is_rejected_full(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, BENCH_NIGHT);
    CHECK(test, alerts_bench_open() && alerts_bench_fill(3));
    CHECK(test, preset_with(UINT32_MAX, 0));
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, false), EVTEST_OK);
    CHECK(test, alerts_bench_rejected(0, &spec, NOTIFY_REJECT_LIST_FULL));
    CHECK(test, preset_with(NOTIFY_CAP + 1u, 0));
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, false), EVTEST_OK);
    CHECK(test, alerts_bench_rejected(0, &spec, NOTIFY_REJECT_LIST_FULL));
    CHECK_EQ_U64(test, alerts_free(alerts_bench_list()), 0);
}

static void t_a_stored_count_past_the_limit_selects_no_record_past_the_array(ctest_t *test) {
    bench_mark huge = {.notification = UINT32_MAX, .person = BENCH_PERSON};
    bench_mark past = {.notification = NOTIFY_CAP + 1u, .person = BENCH_PERSON, .note = "late"};
    CHECK(test, alerts_bench_open() && alerts_bench_fill(3));
    CHECK(test, preset_with(UINT32_MAX, 0));
    CHECK(test, alerts_get(alerts_bench_list(), NOTIFY_CAP) != NULL);
    CHECK(test, alerts_get(alerts_bench_list(), NOTIFY_CAP + 1u) == NULL);
    CHECK(test, alerts_get(alerts_bench_list(), UINT32_MAX) == NULL);
    before = *alerts_bench_list();
    CHECK_EQ_I64(test, alerts_bench_fold_done(&huge, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&past, alerts_bench_now_us()), EVTEST_OK);
    before.n_ignored += 2u;
    CHECK_EQ_MEM(test, alerts_bench_list(), sizeof before, &before, sizeof before);
}

static void t_an_opened_on_a_stored_count_past_the_limit_is_ignored(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, BENCH_NIGHT);
    CHECK(test, alerts_bench_open() && alerts_bench_fill(3));
    CHECK(test, preset_with(UINT32_MAX, 0));
    before = *alerts_bench_list();
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, alerts_bench_now_us()), EVTEST_OK);
    before.n_ignored++;
    CHECK_EQ_MEM(test, alerts_bench_list(), sizeof before, &before, sizeof before);
}

static void t_a_stored_note_use_past_the_pool_leaves_no_room(ctest_t *test) {
    bench_mark noted = {.notification = 1, .person = BENCH_PERSON, .note = "x"};
    bench_mark plain = {.notification = 1, .person = BENCH_PERSON};
    CHECK(test, alerts_bench_open() && alerts_bench_fill(2));
    CHECK(test, preset_with(2, UINT32_MAX));
    CHECK_EQ_U64(test, alerts_note_room(alerts_bench_list()), 0);
    CHECK_EQ_I64(test, alerts_bench_mark(&noted, false), EVTEST_OK);
    CHECK(test, alerts_bench_refused(0, 1, NOTIFY_REJECT_NOTES_FULL));
    CHECK_EQ_I64(test, alerts_bench_mark(&plain, false), EVTEST_OK);
    CHECK(test, alerts_bench_done(0, &plain));
    CHECK_EQ_I64(test, alerts_bench_fold_done(&noted, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->note_bytes, 0);
    CHECK_EQ_U64(test, alerts_bench_list()->note_used, UINT32_MAX);
}

static void t_a_stored_note_reference_past_the_pool_reads_as_no_note(ctest_t *test) {
    CHECK(test, alerts_bench_open() && alerts_bench_fill(1));
    preset = *alerts_bench_list();
    preset.records[0].note_at = UINT32_MAX;
    preset.records[0].note_bytes = 160;
    CHECK_EQ_I64(test, evtest_kit_preset(alerts_bench_kit(), "notify.list", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 1).len, 0);
    preset.records[0].note_at = ALERTS_NOTE_POOL - 159u;
    CHECK_EQ_I64(test, evtest_kit_preset(alerts_bench_kit(), "notify.list", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 1).len, 0);
    preset.records[0].note_at = ALERTS_NOTE_POOL - 160u;
    CHECK_EQ_I64(test, evtest_kit_preset(alerts_bench_kit(), "notify.list", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 1).len, 160);
}

static void t_the_counters_saturate_and_the_open_count_floors_at_zero(ctest_t *test) {
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON};
    CHECK(test, alerts_bench_open() && alerts_bench_fill(1));
    preset = *alerts_bench_list();
    preset.n_ignored = UINT32_MAX;
    preset.n_rejected = UINT32_MAX;
    preset.n_refused = UINT32_MAX;
    preset.n_open = 0;
    CHECK_EQ_I64(test, evtest_kit_preset(alerts_bench_kit(), "notify.list", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_rejected(NOTIFY_KIND_CARD_GAP, 1, NOTIFY_REJECT_BAD_FIELD), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_refused(1, NOTIFY_REQUEST_MARK_DONE, NOTIFY_REJECT_UNKNOWN), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&mark, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&mark, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_list()->n_rejected, UINT32_MAX);
    CHECK_EQ_U64(test, alerts_bench_list()->n_refused, UINT32_MAX);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, UINT32_MAX);
    CHECK_EQ_U64(test, alerts_bench_list()->n_open, 0);
}

static void t_a_stored_open_count_past_the_cap_still_counts_down(ctest_t *test) {
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON};
    CHECK(test, alerts_bench_open() && alerts_bench_fill(2));
    preset = *alerts_bench_list();
    preset.n_open = UINT32_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(alerts_bench_kit(), "notify.list", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&mark, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_list()->n_open, UINT32_MAX - 1u);
}

static void t_a_stored_done_for_a_done_record_keeps_its_first_note(ctest_t *test) {
    bench_mark first = {.notification = 1, .person = BENCH_PERSON, .note = "first"};
    bench_mark second = {.notification = 1, .person = BENCH_PERSON + 1u, .note = "second"};
    CHECK(test, alerts_bench_open() && alerts_bench_fill(1));
    CHECK_EQ_I64(test, alerts_bench_fold_done(&first, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&second, alerts_bench_later_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->done_by, BENCH_PERSON);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 1).len, 5);
    CHECK_EQ_U64(test, alerts_bench_list()->note_used, 5);
}

static void t_every_request_ends_with_one_answer(ctest_t *test) {
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON};
    bench_mark bad = {.notification = 0, .person = BENCH_PERSON};
    bench_mark unknown = {.notification = 5, .person = BENCH_PERSON};
    CHECK(test, alerts_bench_open() && alerts_bench_fill(1));
    for (uint32_t round = 0; round < 3; round++) {
        const bench_mark *sent = round == 0 ? &mark : (round == 1 ? &bad : &unknown);
        CHECK_EQ_I64(test, alerts_bench_mark(sent, true), EVTEST_OK);
        CHECK_EQ_U64(test, alerts_bench_kind(alerts_bench_count() - 1u), NOTIFY_ANSWERED);
    }
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK_EQ_U64(test, alerts_bench_kind(0), NOTIFY_ANSWERED);
}

CTEST_SUITE("alerts_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"a_raise_on_a_stored_count_past_the_limit_is_rejected_full",
             t_a_raise_on_a_stored_count_past_the_limit_is_rejected_full},
            {"a_stored_count_past_the_limit_selects_no_record_past_the_array",
             t_a_stored_count_past_the_limit_selects_no_record_past_the_array},
            {"an_opened_on_a_stored_count_past_the_limit_is_ignored",
             t_an_opened_on_a_stored_count_past_the_limit_is_ignored},
            {"a_stored_note_use_past_the_pool_leaves_no_room", t_a_stored_note_use_past_the_pool_leaves_no_room},
            {"a_stored_note_reference_past_the_pool_reads_as_no_note",
             t_a_stored_note_reference_past_the_pool_reads_as_no_note},
            {"the_counters_saturate_and_the_open_count_floors_at_zero",
             t_the_counters_saturate_and_the_open_count_floors_at_zero},
            {"a_stored_open_count_past_the_cap_still_counts_down", t_a_stored_open_count_past_the_cap_still_counts_down},
            {"a_stored_done_for_a_done_record_keeps_its_first_note",
             t_a_stored_done_for_a_done_record_keeps_its_first_note},
            {"every_request_ends_with_one_answer", t_every_request_ends_with_one_answer})
