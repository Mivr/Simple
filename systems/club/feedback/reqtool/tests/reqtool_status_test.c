#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/reqtool/tests/rtfx.h"

enum { START = RTFX_NOW - 2 * RTFX_DAY, STATUSES = REQUESTS_STATUS_DUPLICATE };

static const char *const feature_words[] = {"", "idea", "accepted", "planned", "in_progress",
                                            "implemented", "declined", "duplicate"};
static const char *const bug_words[] = {"", "reported", "confirmed", "planned", "in_progress",
                                        "fixed", "declined", "duplicate"};

static bool opened(void) {
    return rtfx_open() && rtfx_people() &&
           rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, START, "Export sales by weekday", NULL) == 1 &&
           rtfx_new_request(REQTOOL_REPORT_BUG, RTFX_TEO, START, "Lights stay on", NULL) == 2;
}

static void withdraw(uint32_t person, uint32_t id, const char *note) {
    rtfx_as(person, RTFX_NOW);
    rtfx_args_begin();
    rtfx_args_str("id", rtfx_id(id));
    if (note != NULL) rtfx_args_str("note", note);
    rtfx_call(REQTOOL_WITHDRAW_REQUEST, rtfx_args_end());
}

static void set_status(uint32_t person, uint32_t id, const char *status, const char *duplicate_of) {
    rtfx_as(person, RTFX_NOW);
    rtfx_args_begin();
    rtfx_args_str("id", rtfx_id(id));
    rtfx_args_str("status", status);
    if (duplicate_of != NULL) rtfx_args_str("duplicate_of", duplicate_of);
    rtfx_call(REQTOOL_SET_REQUEST_STATUS, rtfx_args_end());
}

static void t_the_author_withdraws_an_open_request(ctest_t *test) {
    CHECK(test, opened());
    rtfx_mark();
    withdraw(RTFX_MIRA, 1, "found another way");
    CHECK_EQ_STR(test, rtfx_text(),
                 "Withdrawn R-1.\nR-1 feature withdrawn since 2026-11-29 (was idea) NEW MOVED: Export sales by weekday "
                 "| by Mira Dobreva on 2026-11-27 | no comments\n");
    CHECK(test, !rtfx_is_error());
    CHECK_EQ_U64(test, rtfx_new_facts(), 1);
    CHECK_EQ_U64(test, rtfx_new_fact_type(0), REQUESTS_STATUS_SET);
    rtfx_call_id(REQTOOL_GET_REQUEST, RTFX_TEO, RTFX_NOW, 1);
    CHECK(test, strstr(rtfx_text(), "- 2026-11-29 12:00 Mira Dobreva: idea -> withdrawn; note: found another way\n")
                    != NULL);
}

static void t_only_the_author_can_withdraw(ctest_t *test) {
    CHECK(test, opened());
    withdraw(RTFX_TEO, 1, NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: only the author of R-1, Mira Dobreva, can edit or withdraw it; you can comment on it "
                 "instead.\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday | by Mira Dobreva on "
                 "2026-11-27 | no comments\n");
    CHECK(test, rtfx_is_error());
}

static void t_a_finished_request_cannot_be_withdrawn(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, rtfx_move(RTFX_MIRA, START + RTFX_HOUR, 2, "fixed", NULL));
    withdraw(RTFX_TEO, 2, NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: R-2 is fixed; it can be edited or withdrawn only while it is open.\nR-2 bug fixed since "
                 "2026-11-27 (was reported) NEW MOVED: Lights stay on | by Teo Lazarov on 2026-11-27 | no comments\n");
}

static void t_withdrawing_twice_is_already_withdrawn(ctest_t *test) {
    CHECK(test, opened());
    withdraw(RTFX_MIRA, 1, NULL);
    withdraw(RTFX_MIRA, 1, NULL);
    CHECK(test, strstr(rtfx_text(), "Refused: R-1 is already withdrawn.\nR-1 feature withdrawn since") == rtfx_text());
    withdraw(RTFX_TEO, 1, NULL);
    CHECK(test, strstr(rtfx_text(), "Refused: R-1 is already withdrawn.\n") == rtfx_text());
}

static void t_only_the_author_reopens_a_withdrawn_request(ctest_t *test) {
    CHECK(test, opened());
    withdraw(RTFX_MIRA, 1, NULL);
    set_status(RTFX_TEO, 1, "planned", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: R-1 was withdrawn by its author, Mira Dobreva; only the author can reopen it.\nR-1 feature "
                 "withdrawn since 2026-11-29 (was idea) NEW MOVED: Export sales by weekday | by Mira Dobreva on "
                 "2026-11-27 | no comments\n");
    set_status(RTFX_MIRA, 1, "planned", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Status of R-1: withdrawn -> planned.\nR-1 feature planned since 2026-11-29 (was withdrawn) NEW "
                 "MOVED: Export sales by weekday | by Mira Dobreva on 2026-11-27 | no comments\n");
}

static void t_the_same_status_again_is_refused(ctest_t *test) {
    CHECK(test, opened());
    set_status(RTFX_TEO, 2, "Reported", NULL);
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: R-2 is already reported.\nR-2 bug reported since 2026-11-27 NEW: Lights stay on | by Teo "
                 "Lazarov on 2026-11-27 | no comments\n");
    CHECK(test, rtfx_is_error());
}

static void t_a_duplicate_names_another_original_or_is_refused_as_the_same(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_DARA, START, "Sales per weekday", NULL) == 3);
    set_status(RTFX_TEO, 3, "duplicate", "R-1");
    CHECK_EQ_STR(test, rtfx_text(),
                 "Status of R-3: idea -> duplicate of R-1.\nR-3 feature duplicate of R-1 since 2026-11-29 (was idea) "
                 "NEW MOVED: Sales per weekday | by Дара Петкова on 2026-11-27 | no comments\n");
    set_status(RTFX_TEO, 3, "duplicate", "1");
    CHECK(test, strstr(rtfx_text(), "Refused: R-3 is already duplicate of R-1.\n") == rtfx_text());
    set_status(RTFX_TEO, 3, "duplicate", "R-2");
    CHECK(test, strstr(rtfx_text(), "Status of R-3: duplicate -> duplicate of R-2.\n") == rtfx_text());
}

static void t_a_duplicate_of_a_duplicate_names_the_original(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_DARA, START, "Sales per weekday", NULL) == 3);
    set_status(RTFX_TEO, 3, "duplicate", "R-1");
    set_status(RTFX_TEO, 2, "duplicate", "R-3");
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: R-3 is itself a duplicate of R-1; name R-1 as duplicate_of instead.\nR-2 bug reported "
                 "since 2026-11-27 NEW: Lights stay on | by Teo Lazarov on 2026-11-27 | no comments\n");
}

static const char *word_of(uint8_t kind, uint8_t status) {
    return kind == REQUESTS_BUG ? bug_words[status] : feature_words[status];
}

static uint32_t request_in(uint8_t kind, uint8_t status) {
    uint32_t id = rtfx_new_request(kind == REQUESTS_BUG ? REQTOOL_REPORT_BUG : REQTOOL_REQUEST_FEATURE, RTFX_MIRA,
                                   START, "Moving request", NULL);
    if (status == REQUESTS_STATUS_NEW) return id;
    set_status(RTFX_TEO, id, word_of(kind, status), status == STATUSES ? "R-1" : NULL);
    return id;
}

static bool moved_as_told(uint8_t kind, uint8_t from, uint8_t to) {
    uint32_t id = request_in(kind, from);
    const char *expected = rtfx_join(rtfx_join(rtfx_join(rtfx_join("Status of ", rtfx_id(id)), ": "),
                                               word_of(kind, from)),
                                     rtfx_join(" -> ", word_of(kind, to)));
    set_status(RTFX_DARA, id, word_of(kind, to), to == STATUSES ? "R-2" : NULL);
    if (to == STATUSES) expected = rtfx_join(expected, " of R-2");
    return strstr(rtfx_text(), rtfx_join(expected, ".\n")) == rtfx_text() && !rtfx_is_error() &&
           requests_get(rtfx_ctx()->requests, id)->status == to;
}

static void t_every_status_may_follow_every_other_by_anyone(ctest_t *test) {
    uint8_t kind, from, to;
    CHECK(test, opened());
    for (kind = REQUESTS_FEATURE; kind <= REQUESTS_BUG; kind++) {
        for (from = REQUESTS_STATUS_NEW; from <= STATUSES; from++) {
            for (to = REQUESTS_STATUS_NEW; to <= STATUSES; to++) {
                if (from != to) CHECK(test, moved_as_told(kind, from, to));
            }
        }
    }
}

static void t_every_status_set_again_is_refused(ctest_t *test) {
    uint8_t kind, status;
    CHECK(test, opened());
    for (kind = REQUESTS_FEATURE; kind <= REQUESTS_BUG; kind++) {
        for (status = REQUESTS_STATUS_NEW; status <= STATUSES; status++) {
            uint32_t id = request_in(kind, status);
            set_status(RTFX_DARA, id, word_of(kind, status), status == STATUSES ? "R-1" : NULL);
            CHECK(test, strstr(rtfx_text(), rtfx_join(rtfx_join("Refused: ", rtfx_id(id)), " is already ")) ==
                            rtfx_text());
        }
    }
}

static void t_withdrawing_from_each_open_status_works_and_from_each_closed_does_not(ctest_t *test) {
    uint8_t status;
    CHECK(test, opened());
    for (status = REQUESTS_STATUS_NEW; status <= STATUSES; status++) {
        uint32_t id = request_in(REQUESTS_FEATURE, status);
        withdraw(RTFX_MIRA, id, NULL);
        if (requests_is_open(status)) CHECK(test, strstr(rtfx_text(), "Withdrawn ") == rtfx_text());
        else CHECK(test, strstr(rtfx_text(), " it can be edited or withdrawn only while it is open.\n") != NULL);
    }
}

static void t_a_server_side_refusal_without_its_own_text_names_the_reason(ctest_t *test) {
    CHECK(test, opened());
    rtfx_as(RTFX_TEO, 0);
    CHECK(test, rtfx_call(REQTOOL_SET_REQUEST_STATUS, "{\"id\":\"R-1\",\"status\":\"planned\"}"));
    CHECK_EQ_STR(test, rtfx_text(),
                 "Refused: the server refused the command (reason 6); nothing was changed. This is a fault of the "
                 "server: report it with report_bug.\nR-1 feature idea since 2026-11-27 NEW: Export sales by weekday "
                 "| by Mira Dobreva on 2026-11-27 | no comments\n");
    CHECK(test, rtfx_is_error());
}

static void t_a_failed_status_submit_changes_nothing(ctest_t *test) {
    CHECK(test, opened());
    rtfx_fail_submit(1);
    set_status(RTFX_TEO, 1, "planned", NULL);
    CHECK_EQ_STR(test, rtfx_text(), "the server could not store the change; nothing was changed\n");
    CHECK_EQ_U64(test, requests_get(rtfx_ctx()->requests, 1)->status, REQUESTS_STATUS_NEW);
}

static void t_a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, rtfx_move(RTFX_TEO, RTFX_NOW, 1, "declined", rtfx_repeat("н", REQUESTS_NOTE_MAX / 2)));
    CHECK_EQ_U64(test, rtfx_ctx()->history->change[0].note_len, REQUESTS_NOTE_MAX);
    CHECK(test, !rtfx_move(RTFX_TEO, RTFX_NOW, 1, "planned", rtfx_repeat("n", REQUESTS_NOTE_MAX + 1)));
    CHECK_EQ_STR(test, rtfx_text(),
                 "note is too long: 49 bytes, the limit is 48 bytes of UTF-8 (a Latin letter, digit or space is 1 "
                 "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 1 bytes\n");
    withdraw(RTFX_TEO, 2, rtfx_repeat("n", REQUESTS_NOTE_MAX + 1));
    CHECK(test, strstr(rtfx_text(), "note is too long: 49 bytes, the limit is 48 bytes") == rtfx_text());
}

static void t_a_full_history_refuses_status_changes(ctest_t *test) {
    requests_status_t change;
    uint32_t at;
    CHECK(test, opened());
    memset(&change, 0, sizeof change);
    change.at = START;
    change.request = 2;
    change.by = RTFX_MIRA;
    for (at = 0; at < REQUESTS_CHANGES_CAP; at++) {
        change.status = at % 2 == 0 ? REQUESTS_STATUS_ACCEPTED : REQUESTS_STATUS_NEW;
        rtfx_command(REQUESTS_SET_STATUS, &change, sizeof change);
    }
    withdraw(RTFX_MIRA, 1, NULL);
    CHECK(test, strstr(rtfx_text(), "Refused: there is no room for more status changes and edits (4096 in all); "
                                    "nothing was changed. Tell the operator.\nR-1 ") == rtfx_text());
}

CTEST_SUITE("reqtool_status", {"the_author_withdraws_an_open_request", t_the_author_withdraws_an_open_request},
            {"only_the_author_can_withdraw", t_only_the_author_can_withdraw},
            {"a_finished_request_cannot_be_withdrawn", t_a_finished_request_cannot_be_withdrawn},
            {"withdrawing_twice_is_already_withdrawn", t_withdrawing_twice_is_already_withdrawn},
            {"only_the_author_reopens_a_withdrawn_request", t_only_the_author_reopens_a_withdrawn_request},
            {"the_same_status_again_is_refused", t_the_same_status_again_is_refused},
            {"a_duplicate_names_another_original_or_is_refused_as_the_same",
             t_a_duplicate_names_another_original_or_is_refused_as_the_same},
            {"a_duplicate_of_a_duplicate_names_the_original", t_a_duplicate_of_a_duplicate_names_the_original},
            {"every_status_may_follow_every_other_by_anyone", t_every_status_may_follow_every_other_by_anyone},
            {"every_status_set_again_is_refused", t_every_status_set_again_is_refused},
            {"withdrawing_from_each_open_status_works_and_each_closed_not",
             t_withdrawing_from_each_open_status_works_and_from_each_closed_does_not},
            {"a_server_side_refusal_without_its_own_text_names_the_reason",
             t_a_server_side_refusal_without_its_own_text_names_the_reason},
            {"a_failed_status_submit_changes_nothing", t_a_failed_status_submit_changes_nothing},
            {"a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not",
             t_a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not},
            {"a_full_history_refuses_status_changes", t_a_full_history_refuses_status_changes})
