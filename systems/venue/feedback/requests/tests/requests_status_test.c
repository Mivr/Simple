#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"

static char note[FEEDBACK_NOTE_MAX + 2];

static bool start(void) {
    return requests_bench_open() && bench_seed_request(BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Lamps", "Dim.") == 1 &&
           bench_seed_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", "") == 2;
}

static bool refused(const bench_status *change, uint8_t reason) {
    bench_refusal refusal = {.command = FEEDBACK_COMMAND_SET_STATUS, .reason = reason, .subject = change->request,
                             .tool = FEEDBACK_TOOL_SET_REQUEST_STATUS};
    if (bench_status_request(change) != EVTEST_OK) return false;
    return bench_refused_as(&refusal);
}

static bool settled(const bench_status *change) {
    return bench_status_request(change) == EVTEST_OK && bench_only_kind(FEEDBACK_STATUS_SET);
}

static bool changes_full(void) {
    memcpy(bench_image(), requests_bench_book(), sizeof *requests_bench_book());
    bench_image()->n_changes = FEEDBACK_CHANGES_CAP;
    return bench_preset_image();
}

static void t_set_status_emits_status_set_with_from(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_PLANNED, note};
    feedback_status_set expected = {.request = 1, .changer = BENCH_TEO, .note_bytes = FEEDBACK_NOTE_MAX,
                                    .status = FEEDBACK_STATUS_PLANNED, .from_status = FEEDBACK_STATUS_NEW};
    memset(note, 'n', FEEDBACK_NOTE_MAX);
    CHECK(test, start());
    CHECK(test, settled(&change));
    CHECK_EQ_MEM(test, bench_payload(0), sizeof expected, &expected, sizeof expected);
    CHECK_EQ_MEM(test, bench_payload(0) + sizeof expected, FEEDBACK_NOTE_MAX, note, FEEDBACK_NOTE_MAX);
    CHECK(test, bench_changed_as(FEEDBACK_TOOL_SET_REQUEST_STATUS, 1));
}

static void t_set_status_duplicate_names_the_original(ctest_t *test) {
    bench_status change = {BENCH_MIRA, 2, 1, FEEDBACK_STATUS_DUPLICATE, NULL};
    feedback_status_set got;
    CHECK(test, start());
    CHECK(test, settled(&change));
    memcpy(&got, bench_payload(0), sizeof got);
    CHECK_EQ_U64(test, got.duplicate_of, 1);
    CHECK_EQ_U64(test, got.from_status, FEEDBACK_STATUS_NEW);
}

static void t_set_status_malformed(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_PLANNED, NULL};
    CHECK(test, start());
    bench_set_time(0);
    CHECK(test, refused(&change, FEEDBACK_REJECT_MALFORMED));
    bench_set_time(bench_seconds(BENCH_NOW));
    change.duplicate_of = 2;
    CHECK(test, refused(&change, FEEDBACK_REJECT_MALFORMED));
    CHECK_EQ_U64(test, requests_bench_book()->n_rejected, 2);
}

static void t_set_status_nobody(ctest_t *test) {
    bench_status change = {0, 1, 0, FEEDBACK_STATUS_PLANNED, NULL};
    CHECK(test, start());
    CHECK(test, refused(&change, FEEDBACK_REJECT_NOBODY));
}

static void t_set_status_unknown(ctest_t *test) {
    bench_status change = {BENCH_TEO, 3, 0, FEEDBACK_STATUS_PLANNED, NULL};
    CHECK(test, start());
    CHECK(test, refused(&change, FEEDBACK_REJECT_UNKNOWN));
    change.request = 0;
    CHECK(test, refused(&change, FEEDBACK_REJECT_UNKNOWN));
}

static void t_set_status_bad_status(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, 0, NULL};
    CHECK(test, start());
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_STATUS));
    change.status = FEEDBACK_STATUS_WITHDRAWN + 1;
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_STATUS));
}

static void t_set_status_bad_text(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_PLANNED, "two\nlines"};
    CHECK(test, start());
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_TEXT));
    change.note = "tab\there";
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_TEXT));
    change.note = "bell\x7f";
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_TEXT));
    change.note = "cut \xd0";
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_TEXT));
    change.note = "overlong \xc0\xaf";
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_TEXT));
    change.note = "\xd0\x9d\xd0\xb5 \xf0\x9f\x8e\x89";
    CHECK(test, settled(&change));
}

static void t_a_note_with_a_zero_byte_is_bad_text(ctest_t *test) {
    feedback_set_status request = {.call = requests_bench_call(BENCH_TEO, FEEDBACK_TOOL_SET_REQUEST_STATUS), .request = 1,
                                   .note_bytes = 4, .status = FEEDBACK_STATUS_PLANNED};
    bench_message message = {FEEDBACK_SET_STATUS, &request, sizeof request, {"z\0ro", 4}, {NULL, 0}};
    bench_refusal expected = {.command = FEEDBACK_COMMAND_SET_STATUS, .reason = FEEDBACK_REJECT_BAD_TEXT, .subject = 1,
                              .tool = FEEDBACK_TOOL_SET_REQUEST_STATUS};
    CHECK(test, start());
    CHECK_EQ_I64(test, requests_bench_step(&message), EVTEST_OK);
    CHECK(test, bench_refused_as(&expected));
}

static void t_set_status_same_status(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_NEW, NULL};
    bench_status duplicate = {BENCH_MIRA, 2, 1, FEEDBACK_STATUS_DUPLICATE, NULL};
    CHECK(test, start());
    CHECK(test, refused(&change, FEEDBACK_REJECT_SAME_STATUS));
    CHECK(test, bench_seed_status(&duplicate));
    CHECK(test, refused(&duplicate, FEEDBACK_REJECT_SAME_STATUS));
}

static void t_set_status_withdrawn(ctest_t *test) {
    bench_status withdraw = {BENCH_MIRA, 1, 0, FEEDBACK_STATUS_WITHDRAWN, NULL};
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_ACCEPTED, NULL};
    CHECK(test, start());
    CHECK(test, bench_seed_status(&withdraw));
    CHECK(test, refused(&change, FEEDBACK_REJECT_WITHDRAWN));
}

static void t_set_status_not_author(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_WITHDRAWN, NULL};
    CHECK(test, start());
    CHECK(test, refused(&change, FEEDBACK_REJECT_NOT_AUTHOR));
}

static void t_set_status_closed(ctest_t *test) {
    bench_status done = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_DONE, NULL};
    bench_status change = {BENCH_MIRA, 1, 0, FEEDBACK_STATUS_WITHDRAWN, NULL};
    CHECK(test, start());
    CHECK(test, bench_seed_status(&done));
    CHECK(test, refused(&change, FEEDBACK_REJECT_CLOSED));
}

static void t_set_status_bad_duplicate(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_DUPLICATE, NULL};
    bench_status second = {BENCH_TEO, 2, 3, FEEDBACK_STATUS_DUPLICATE, NULL};
    feedback_answered answered;
    CHECK(test, start());
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_DUPLICATE));
    change.duplicate_of = 3;
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_DUPLICATE));
    change.duplicate_of = 1;
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_DUPLICATE));
    CHECK_EQ_U64(test, bench_seed_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Bell", ""), 3);
    CHECK(test, bench_seed_status(&second));
    change.duplicate_of = 2;
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_DUPLICATE));
    memcpy(&answered, bench_payload(1), sizeof answered);
    CHECK_EQ_U64(test, answered.duplicate_of, 2);
}

static void t_set_status_changes_full(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_PLANNED, NULL};
    CHECK(test, start());
    CHECK(test, changes_full());
    CHECK(test, refused(&change, FEEDBACK_REJECT_CHANGES_FULL));
}

static void t_set_status_checks_run_in_the_listed_order(ctest_t *test) {
    bench_status change = {0, 3, 0, 0, "a\tb"};
    CHECK(test, start());
    CHECK(test, changes_full());
    bench_set_time(0);
    CHECK(test, refused(&change, FEEDBACK_REJECT_MALFORMED));
    bench_set_time(bench_seconds(BENCH_NOW));
    CHECK(test, refused(&change, FEEDBACK_REJECT_NOBODY));
    change.person = BENCH_TEO;
    CHECK(test, refused(&change, FEEDBACK_REJECT_UNKNOWN));
    change.request = 1;
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_STATUS));
    change.status = FEEDBACK_STATUS_NEW;
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_TEXT));
}

static void t_set_status_checks_run_in_the_listed_order_after_the_text(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_NEW, "fine"};
    CHECK(test, start());
    CHECK(test, changes_full());
    CHECK(test, refused(&change, FEEDBACK_REJECT_SAME_STATUS));
    change.status = FEEDBACK_STATUS_WITHDRAWN;
    CHECK(test, refused(&change, FEEDBACK_REJECT_NOT_AUTHOR));
    change.status = FEEDBACK_STATUS_DUPLICATE;
    CHECK(test, refused(&change, FEEDBACK_REJECT_BAD_DUPLICATE));
    change.duplicate_of = 2;
    CHECK(test, refused(&change, FEEDBACK_REJECT_CHANGES_FULL));
}

static void t_only_the_author_reopens_a_withdrawn_request(ctest_t *test) {
    bench_status withdraw = {BENCH_MIRA, 1, 0, FEEDBACK_STATUS_WITHDRAWN, NULL};
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_DONE, NULL};
    CHECK(test, start());
    CHECK(test, bench_seed_status(&withdraw));
    CHECK(test, refused(&change, FEEDBACK_REJECT_WITHDRAWN));
    change.person = BENCH_MIRA;
    CHECK(test, settled(&change));
}

CTEST_SUITE("requests_status",
            {"set_status_emits_status_set_with_from", t_set_status_emits_status_set_with_from},
            {"set_status_duplicate_names_the_original", t_set_status_duplicate_names_the_original},
            {"set_status_malformed", t_set_status_malformed},
            {"set_status_nobody", t_set_status_nobody},
            {"set_status_unknown", t_set_status_unknown},
            {"set_status_bad_status", t_set_status_bad_status},
            {"set_status_bad_text", t_set_status_bad_text},
            {"a_note_with_a_zero_byte_is_bad_text", t_a_note_with_a_zero_byte_is_bad_text},
            {"set_status_same_status", t_set_status_same_status},
            {"set_status_withdrawn", t_set_status_withdrawn},
            {"set_status_not_author", t_set_status_not_author},
            {"set_status_closed", t_set_status_closed},
            {"set_status_bad_duplicate", t_set_status_bad_duplicate},
            {"set_status_changes_full", t_set_status_changes_full},
            {"set_status_checks_run_in_the_listed_order", t_set_status_checks_run_in_the_listed_order},
            {"set_status_checks_run_in_the_listed_order_after_the_text",
             t_set_status_checks_run_in_the_listed_order_after_the_text},
            {"only_the_author_reopens_a_withdrawn_request", t_only_the_author_reopens_a_withdrawn_request})
