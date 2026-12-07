#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"

enum { SAME_BY_ANOTHER, WITHDRAW_BY_AUTHOR, WITHDRAW_BY_ANOTHER, EDIT_BY_AUTHOR, EDIT_BY_ANOTHER, COMMENT_BY_ANYONE, ACTIONS };

enum { NO_REASON = 0, NO_FACT = 0xFF };

static uint32_t original_for(uint8_t status) {
    return status == FEEDBACK_STATUS_DUPLICATE ? 2u : 0u;
}

static bool bring_to(uint8_t status) {
    bench_status first = {BENCH_TEO, 1, original_for(status), status, NULL};
    bench_status withdrawn = {BENCH_MIRA, 1, 0, FEEDBACK_STATUS_WITHDRAWN, NULL};
    bool opened = requests_bench_open() && bench_seed_request(BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Lamps", "Dim.") == 1 &&
                  bench_seed_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", "") == 2 &&
                  bench_seed_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Bell", "") == 3;
    if (!opened || status == FEEDBACK_STATUS_NEW) return opened;
    return bench_seed_status(status == FEEDBACK_STATUS_WITHDRAWN ? &withdrawn : &first);
}

static uint8_t reason_of_last(void) {
    if (requests_bench_kind(0) == FEEDBACK_REJECTED) return bench_payload(0)[offsetof(feedback_rejected, reason)];
    return requests_bench_outputs() == 0 ? NO_FACT : NO_REASON;
}

static uint8_t set_status(uint32_t person, uint8_t status, uint32_t duplicate_of) {
    bench_status change = {person, 1, duplicate_of, status, NULL};
    if (bench_status_request(&change) != EVTEST_OK) return NO_FACT;
    return reason_of_last();
}

static uint8_t act(uint8_t status, int action) {
    bench_edit edit = {BENCH_MIRA, 1, FEEDBACK_EDITS_TITLE, "Lights", NULL};
    switch (action) {
    case SAME_BY_ANOTHER: return set_status(BENCH_TEO, status, original_for(status));
    case WITHDRAW_BY_AUTHOR: return set_status(BENCH_MIRA, FEEDBACK_STATUS_WITHDRAWN, 0);
    case WITHDRAW_BY_ANOTHER: return set_status(BENCH_TEO, FEEDBACK_STATUS_WITHDRAWN, 0);
    case EDIT_BY_AUTHOR: break;
    case EDIT_BY_ANOTHER: edit.person = BENCH_TEO; break;
    default: return bench_comment_request(BENCH_TEO, 1, "Seen") == EVTEST_OK ? reason_of_last() : NO_FACT;
    }
    return bench_edit_request(&edit) == EVTEST_OK ? reason_of_last() : NO_FACT;
}

static uint8_t status_after(uint8_t status, int action, uint8_t reason) {
    return action == WITHDRAW_BY_AUTHOR && reason == NO_REASON ? FEEDBACK_STATUS_WITHDRAWN : status;
}

static void check_columns(ctest_t *test, uint8_t status, const uint8_t expected[ACTIONS]) {
    for (int action = 0; action < ACTIONS; action++) {
        uint8_t reason;
        CHECK(test, bring_to(status));
        CHECK_EQ_U64(test, requests_bench_book()->request[0].status, status);
        reason = act(status, action);
        CHECK_EQ_U64(test, reason, expected[action]);
        CHECK_EQ_U64(test, requests_bench_book()->request[0].status, status_after(status, action, reason));
    }
}

static void check_set_another_status(ctest_t *test, uint8_t status, uint32_t person, uint8_t expected) {
    for (uint8_t next = FEEDBACK_STATUS_NEW; next <= FEEDBACK_STATUS_WITHDRAWN; next++) {
        uint8_t prev;
        if (next == status || next == FEEDBACK_STATUS_WITHDRAWN) continue;
        CHECK(test, bring_to(status));
        prev = requests_bench_book()->request[0].prev_status;
        CHECK_EQ_U64(test, set_status(person, next, original_for(next)), expected);
        CHECK_EQ_U64(test, requests_bench_book()->request[0].status, expected == NO_REASON ? next : status);
        CHECK_EQ_U64(test, requests_bench_book()->request[0].prev_status, expected == NO_REASON ? status : prev);
    }
}

static const uint8_t open_row[ACTIONS] = {FEEDBACK_REJECT_SAME_STATUS, NO_REASON, FEEDBACK_REJECT_NOT_AUTHOR, NO_REASON,
                                          FEEDBACK_REJECT_NOT_AUTHOR, NO_REASON};
static const uint8_t closed_row[ACTIONS] = {FEEDBACK_REJECT_SAME_STATUS, FEEDBACK_REJECT_CLOSED,
                                            FEEDBACK_REJECT_NOT_AUTHOR, FEEDBACK_REJECT_CLOSED,
                                            FEEDBACK_REJECT_NOT_AUTHOR, NO_REASON};
static const uint8_t withdrawn_row[ACTIONS] = {FEEDBACK_REJECT_SAME_STATUS, FEEDBACK_REJECT_SAME_STATUS,
                                               FEEDBACK_REJECT_SAME_STATUS, FEEDBACK_REJECT_CLOSED,
                                               FEEDBACK_REJECT_NOT_AUTHOR, NO_REASON};

static void t_open_request_row(ctest_t *test) {
    for (uint8_t status = FEEDBACK_STATUS_NEW; status <= FEEDBACK_STATUS_IN_PROGRESS; status++) {
        check_set_another_status(test, status, BENCH_TEO, NO_REASON);
        check_columns(test, status, open_row);
    }
}

static void t_closed_request_row(ctest_t *test) {
    for (uint8_t status = FEEDBACK_STATUS_DONE; status <= FEEDBACK_STATUS_DUPLICATE; status++) {
        check_set_another_status(test, status, BENCH_TEO, NO_REASON);
        check_columns(test, status, closed_row);
    }
}

static void t_withdrawn_request_row(ctest_t *test) {
    check_set_another_status(test, FEEDBACK_STATUS_WITHDRAWN, BENCH_MIRA, NO_REASON);
    check_set_another_status(test, FEEDBACK_STATUS_WITHDRAWN, BENCH_TEO, FEEDBACK_REJECT_WITHDRAWN);
    check_columns(test, FEEDBACK_STATUS_WITHDRAWN, withdrawn_row);
    CHECK(test, bring_to(FEEDBACK_STATUS_WITHDRAWN));
    CHECK_EQ_U64(test, set_status(BENCH_MIRA, FEEDBACK_STATUS_WITHDRAWN, 0), FEEDBACK_REJECT_SAME_STATUS);
}

static void t_edit_and_comment_leave_the_status_and_its_time(ctest_t *test) {
    CHECK(test, bring_to(FEEDBACK_STATUS_PLANNED));
    bench_set_time(bench_seconds(BENCH_NOW + 120));
    CHECK_EQ_U64(test, act(FEEDBACK_STATUS_PLANNED, EDIT_BY_AUTHOR), NO_REASON);
    CHECK_EQ_U64(test, act(FEEDBACK_STATUS_PLANNED, COMMENT_BY_ANYONE), NO_REASON);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].status, FEEDBACK_STATUS_PLANNED);
    CHECK_EQ_I64(test, requests_bench_book()->request[0].changed_utc, BENCH_NOW);
    CHECK_EQ_I64(test, requests_bench_book()->request[0].edited_utc, BENCH_NOW + 120);
    CHECK_EQ_I64(test, requests_bench_book()->request[0].commented_utc, BENCH_NOW + 120);
    CHECK_EQ_U64(test, requests_bench_book()->n_changes, 2);
}

static void t_duplicate_may_move_to_another_original(ctest_t *test) {
    CHECK(test, bring_to(FEEDBACK_STATUS_DUPLICATE));
    CHECK_EQ_U64(test, requests_bench_book()->request[0].duplicate_of, 2);
    CHECK_EQ_U64(test, set_status(BENCH_TEO, FEEDBACK_STATUS_DUPLICATE, 3), NO_REASON);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].duplicate_of, 3);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].prev_status, FEEDBACK_STATUS_DUPLICATE);
    CHECK_EQ_U64(test, set_status(BENCH_TEO, FEEDBACK_STATUS_ACCEPTED, 0), NO_REASON);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].duplicate_of, 0);
}

static void t_a_new_request_starts_in_new(ctest_t *test) {
    CHECK(test, bring_to(FEEDBACK_STATUS_NEW));
    CHECK_EQ_U64(test, requests_bench_book()->request[0].status, FEEDBACK_STATUS_NEW);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].prev_status, 0);
    CHECK(test, requests_title_complete(requests_bench_book(), 1));
    CHECK_EQ_I64(test, requests_bench_book()->request[0].changed_utc, BENCH_NOW);
}

static void t_changed_utc_is_the_head_time(ctest_t *test) {
    const requests_entry *entry;
    CHECK(test, requests_bench_open());
    bench_set_time(bench_seconds(BENCH_NOW + 5));
    CHECK_EQ_I64(test, bench_open_request(BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Lamps", "Dim."), EVTEST_OK);
    entry = requests_get(requests_bench_book(), 1);
    CHECK_EQ_I64(test, entry->created_utc, BENCH_NOW + 5);
    CHECK_EQ_I64(test, entry->changed_utc, BENCH_NOW + 5);
    bench_set_time(bench_seconds(BENCH_NOW + 900) + 999999);
    CHECK_EQ_U64(test, set_status(BENCH_TEO, FEEDBACK_STATUS_PLANNED, 0), NO_REASON);
    CHECK_EQ_I64(test, entry->changed_utc, BENCH_NOW + 900);
    CHECK_EQ_I64(test, entry->created_utc, BENCH_NOW + 5);
    CHECK_EQ_I64(test, requests_bench_book()->change[0].time_utc, BENCH_NOW + 900);
    CHECK_EQ_U64(test, entry->changed_by, BENCH_TEO);
}

static void t_a_step_of_unknown_time_is_refused_and_stores_no_time(ctest_t *test) {
    CHECK(test, bring_to(FEEDBACK_STATUS_NEW));
    bench_set_time(INT64_MIN);
    CHECK_EQ_U64(test, set_status(BENCH_TEO, FEEDBACK_STATUS_PLANNED, 0), FEEDBACK_REJECT_MALFORMED);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].status, FEEDBACK_STATUS_NEW);
    CHECK_EQ_I64(test, requests_bench_book()->request[0].changed_utc, BENCH_NOW);
}

CTEST_SUITE("requests_state",
            {"open_request_row", t_open_request_row},
            {"closed_request_row", t_closed_request_row},
            {"withdrawn_request_row", t_withdrawn_request_row},
            {"edit_and_comment_leave_the_status_and_its_time", t_edit_and_comment_leave_the_status_and_its_time},
            {"duplicate_may_move_to_another_original", t_duplicate_may_move_to_another_original},
            {"a_new_request_starts_in_new", t_a_new_request_starts_in_new},
            {"changed_utc_is_the_head_time", t_changed_utc_is_the_head_time},
            {"a_step_of_unknown_time_is_refused_and_stores_no_time", t_a_step_of_unknown_time_is_refused_and_stores_no_time})
