#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"

static char title[FEEDBACK_TITLE_MAX + 2];
static char body[FEEDBACK_BODY_MAX + 2];

static bool start(void) {
    return requests_bench_open() && bench_seed_request(BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Lamps", "Dim.") == 1;
}

static bool edit_refused(const bench_edit *change, uint8_t reason) {
    bench_refusal refusal = {.command = FEEDBACK_COMMAND_EDIT, .reason = reason, .subject = change->request,
                             .tool = FEEDBACK_TOOL_EDIT_REQUEST};
    if (reason == FEEDBACK_REJECT_BAD_TEXT) {
        refusal.field = (change->edits & FEEDBACK_EDITS_TITLE) != 0 ? FEEDBACK_FIELD_TITLE : FEEDBACK_FIELD_BODY;
    }
    if (bench_edit_request(change) != EVTEST_OK) return false;
    return bench_refused_as(&refusal);
}

static bool changes_full(void) {
    memcpy(bench_image(), requests_bench_book(), sizeof *requests_bench_book());
    bench_image()->n_changes = FEEDBACK_CHANGES_CAP;
    return bench_preset_image();
}

static void t_edit_emits_edited_as_a_copy(ctest_t *test) {
    feedback_edited edited = {.request = 1, .editor = BENCH_MIRA, .title_bytes = FEEDBACK_TITLE_MAX,
                              .body_bytes = FEEDBACK_BODY_MAX, .edits = FEEDBACK_EDITS_ALL};
    bench_edit change = {BENCH_MIRA, 1, FEEDBACK_EDITS_ALL, title, body};
    memset(title, 't', FEEDBACK_TITLE_MAX);
    memset(body, 'b', FEEDBACK_BODY_MAX);
    CHECK(test, start());
    CHECK_EQ_I64(test, bench_edit_request(&change), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_EDITED));
    CHECK_EQ_MEM(test, bench_payload(0), sizeof edited, &edited, sizeof edited);
    CHECK_EQ_MEM(test, bench_payload(0) + sizeof edited, FEEDBACK_TITLE_MAX, title, FEEDBACK_TITLE_MAX);
    CHECK_EQ_MEM(test, bench_payload(0) + sizeof edited + FEEDBACK_TITLE_MAX, FEEDBACK_BODY_MAX, body, FEEDBACK_BODY_MAX);
    CHECK(test, bench_changed_as(FEEDBACK_TOOL_EDIT_REQUEST, 1));
    CHECK(test, requests_bench_text_is(requests_title(requests_bench_book(), 1), title));
}

static void t_edit_malformed(ctest_t *test) {
    bench_edit change = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "abc"};
    CHECK(test, start());
    bench_set_time(0);
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_MALFORMED));
    bench_set_time(bench_seconds(BENCH_NOW));
    change = (bench_edit){BENCH_MIRA, 1, 0, NULL, NULL};
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_MALFORMED));
    change = (bench_edit){BENCH_MIRA, 1, FEEDBACK_EDITS_BODY | 4, NULL, "abc"};
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_MALFORMED));
    change = (bench_edit){BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, "abc", NULL};
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_MALFORMED));
    change = (bench_edit){BENCH_MIRA, 1, FEEDBACK_EDITS_TITLE, "abc", "abc"};
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_MALFORMED));
}

static void t_edit_nobody(ctest_t *test) {
    bench_edit change = {0, 1, FEEDBACK_EDITS_BODY, NULL, "abc"};
    CHECK(test, start());
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_NOBODY));
}

static void t_edit_unknown(ctest_t *test) {
    bench_edit change = {BENCH_MIRA, 2, FEEDBACK_EDITS_BODY, NULL, "abc"};
    CHECK(test, start());
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_UNKNOWN));
    change.request = 0;
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_UNKNOWN));
}

static void t_edit_not_author(ctest_t *test) {
    bench_edit change = {BENCH_TEO, 1, FEEDBACK_EDITS_BODY, NULL, "abc"};
    CHECK(test, start());
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_NOT_AUTHOR));
}

static void t_edit_closed(ctest_t *test) {
    bench_edit change = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "abc"};
    bench_status declined = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_DECLINED, NULL};
    CHECK(test, start());
    CHECK(test, bench_seed_status(&declined));
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_CLOSED));
}

static void t_edit_bad_length(ctest_t *test) {
    bench_edit change = {BENCH_MIRA, 1, FEEDBACK_EDITS_TITLE, "", NULL};
    memset(title, 't', sizeof title - 1u);
    memset(body, 'b', sizeof body - 1u);
    CHECK(test, start());
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_BAD_LENGTH));
    change.title = title;
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_BAD_LENGTH));
    change = (bench_edit){BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, body};
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_BAD_LENGTH));
    change.body = "";
    CHECK_EQ_I64(test, bench_edit_request(&change), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_EDITED));
}

static void t_edit_changes_full(ctest_t *test) {
    bench_edit change = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "abc"};
    CHECK(test, start());
    CHECK(test, changes_full());
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_CHANGES_FULL));
}

static void t_edit_checks_run_in_the_listed_order(ctest_t *test) {
    bench_edit change = {0, 1, FEEDBACK_EDITS_TITLE, "", NULL};
    bench_status planned = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_PLANNED, NULL};
    CHECK(test, start());
    CHECK(test, changes_full());
    bench_set_time(0);
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_MALFORMED));
    bench_set_time(bench_seconds(BENCH_NOW));
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_NOBODY));
    change.person = BENCH_TEO;
    change.request = 2;
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_UNKNOWN));
    change.request = 1;
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_NOT_AUTHOR));
    change.person = BENCH_MIRA;
    CHECK(test, bench_seed_status(&planned));
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_BAD_LENGTH));
    change.title = "Hi";
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_CHANGES_FULL));
}

static void t_edit_bad_text(ctest_t *test) {
    bench_edit change = {BENCH_MIRA, 1, FEEDBACK_EDITS_TITLE, "La\tmp", NULL};
    CHECK(test, start());
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_BAD_TEXT));
    change = (bench_edit){BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "a\r\nb"};
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_BAD_TEXT));
    change.body = "ab\x7f";
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_BAD_TEXT));
    change.body = "cut \xd0";
    CHECK(test, edit_refused(&change, FEEDBACK_REJECT_BAD_TEXT));
    change.body = "a\tb\nc \xd0\x9d";
    CHECK_EQ_I64(test, bench_edit_request(&change), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_EDITED));
}

static void t_an_edit_resets_only_the_edited_field(ctest_t *test) {
    bench_edit clear = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, ""};
    bench_edit retitle = {BENCH_MIRA, 1, FEEDBACK_EDITS_TITLE, "Lights", NULL};
    bench_edit rebody = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "Too dim."};
    CHECK(test, start());
    CHECK_EQ_I64(test, bench_edit_request(&clear), EVTEST_OK);
    CHECK(test, requests_body_complete(requests_bench_book(), 1) && requests_bench_text_is(requests_title(requests_bench_book(), 1), "Lamps"));
    CHECK_EQ_I64(test, bench_edit_request(&retitle), EVTEST_OK);
    CHECK(test, requests_bench_text_is(requests_title(requests_bench_book(), 1), "Lights"));
    CHECK_EQ_I64(test, bench_edit_request(&rebody), EVTEST_OK);
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 1), "Too dim."));
    CHECK(test, requests_bench_text_is(requests_title(requests_bench_book(), 1), "Lights"));
}

CTEST_SUITE("requests_edit",
            {"edit_emits_edited_as_a_copy", t_edit_emits_edited_as_a_copy},
            {"edit_malformed", t_edit_malformed},
            {"edit_nobody", t_edit_nobody},
            {"edit_unknown", t_edit_unknown},
            {"edit_not_author", t_edit_not_author},
            {"edit_closed", t_edit_closed},
            {"edit_bad_length", t_edit_bad_length},
            {"edit_changes_full", t_edit_changes_full},
            {"edit_checks_run_in_the_listed_order", t_edit_checks_run_in_the_listed_order},
            {"edit_bad_text", t_edit_bad_text},
            {"an_edit_resets_only_the_edited_field", t_an_edit_resets_only_the_edited_field})
