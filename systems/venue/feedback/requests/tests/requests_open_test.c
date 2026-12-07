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

static bool open_refused(uint32_t person, uint8_t kind, const char *text, uint8_t reason) {
    bench_refusal refusal = {.command = FEEDBACK_COMMAND_OPEN, .reason = reason, .tool = FEEDBACK_TOOL_REQUEST_FEATURE};
    if (bench_open_request(person, kind, text, "") != EVTEST_OK) return false;
    return bench_refused_as(&refusal);
}

static void t_open_emits_opened_with_the_next_id(ctest_t *test) {
    feedback_opened opened = {.request = 2, .author = BENCH_TEO, .title_bytes = FEEDBACK_TITLE_MAX,
                              .body_bytes = FEEDBACK_BODY_MAX, .kind = FEEDBACK_KIND_BUG};
    memset(title, 't', FEEDBACK_TITLE_MAX);
    memset(body, 'b', FEEDBACK_BODY_MAX);
    CHECK(test, start());
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, title, body), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_OPENED));
    CHECK_EQ_U64(test, bench_length(0), sizeof opened + FEEDBACK_TITLE_BODY_MAX);
    CHECK_EQ_MEM(test, bench_payload(0), sizeof opened, &opened, sizeof opened);
    CHECK_EQ_MEM(test, bench_payload(0) + sizeof opened, FEEDBACK_TITLE_MAX, title, FEEDBACK_TITLE_MAX);
    CHECK_EQ_MEM(test, bench_payload(0) + sizeof opened + FEEDBACK_TITLE_MAX, FEEDBACK_BODY_MAX, body, FEEDBACK_BODY_MAX);
    CHECK(test, bench_changed_as(FEEDBACK_TOOL_REQUEST_FEATURE, 2));
    CHECK_EQ_U64(test, requests_bench_book()->n_requests, 2);
}

static void t_title_and_body_in_one_request(ctest_t *test) {
    const requests_entry *entry;
    CHECK(test, requests_bench_open());
    CHECK_EQ_I64(test, bench_open_request(BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Warmer lamps", "Dim them at night.\nPlease."),
                 EVTEST_OK);
    CHECK_EQ_U64(test, requests_bench_outputs(), 2);
    entry = requests_get(requests_bench_book(), 1);
    CHECK(test, entry != NULL);
    CHECK_EQ_U64(test, entry->author, BENCH_MIRA);
    CHECK_EQ_U64(test, entry->status, FEEDBACK_STATUS_NEW);
    CHECK(test, requests_bench_text_is(requests_title(requests_bench_book(), 1), "Warmer lamps"));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 1), "Dim them at night.\nPlease."));
    CHECK(test, requests_title_complete(requests_bench_book(), 1) && requests_body_complete(requests_bench_book(), 1));
}

static void t_open_malformed(ctest_t *test) {
    CHECK(test, start());
    bench_set_time(0);
    CHECK(test, open_refused(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", FEEDBACK_REJECT_MALFORMED));
    bench_set_time(bench_seconds(-5));
    CHECK(test, open_refused(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", FEEDBACK_REJECT_MALFORMED));
    bench_set_time(INT64_MIN);
    CHECK(test, open_refused(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", FEEDBACK_REJECT_MALFORMED));
    CHECK_EQ_U64(test, requests_bench_book()->n_requests, 1);
    CHECK_EQ_U64(test, requests_bench_book()->n_rejected, 3);
}

static void t_open_nobody(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, open_refused(0, FEEDBACK_KIND_BUG, "Door", FEEDBACK_REJECT_NOBODY));
}

static void t_open_bad_kind(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, open_refused(BENCH_TEO, 0, "Door", FEEDBACK_REJECT_BAD_KIND));
    CHECK(test, open_refused(BENCH_TEO, 3, "Door", FEEDBACK_REJECT_BAD_KIND));
}

static void t_open_bad_length(ctest_t *test) {
    CHECK(test, start());
    memset(title, 't', sizeof title - 1u);
    memset(body, 'b', sizeof body - 1u);
    CHECK(test, open_refused(BENCH_TEO, FEEDBACK_KIND_FEATURE, "", FEEDBACK_REJECT_BAD_LENGTH));
    CHECK(test, open_refused(BENCH_TEO, FEEDBACK_KIND_FEATURE, title, FEEDBACK_REJECT_BAD_LENGTH));
    title[FEEDBACK_TITLE_MAX] = '\0';
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_FEATURE, "Door", body), EVTEST_OK);
    CHECK_EQ_U64(test, requests_bench_kind(0), FEEDBACK_REJECTED);
    body[FEEDBACK_BODY_MAX] = '\0';
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_FEATURE, title, body), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_OPENED));
}

static void t_open_full(ctest_t *test) {
    CHECK(test, start());
    memcpy(bench_image(), requests_bench_book(), sizeof *requests_bench_book());
    bench_image()->n_requests = FEEDBACK_CAP;
    CHECK(test, bench_preset_image());
    CHECK(test, open_refused(BENCH_TEO, FEEDBACK_KIND_FEATURE, "Door", FEEDBACK_REJECT_FULL));
}

static void t_open_checks_run_in_the_listed_order(ctest_t *test) {
    CHECK(test, start());
    memcpy(bench_image(), requests_bench_book(), sizeof *requests_bench_book());
    bench_image()->n_requests = FEEDBACK_CAP;
    CHECK(test, bench_preset_image());
    bench_set_time(0);
    CHECK(test, open_refused(0, 9, "", FEEDBACK_REJECT_MALFORMED));
    bench_set_time(bench_seconds(BENCH_NOW));
    CHECK(test, open_refused(0, 9, "", FEEDBACK_REJECT_NOBODY));
    CHECK(test, open_refused(BENCH_TEO, 9, "", FEEDBACK_REJECT_BAD_KIND));
    CHECK(test, open_refused(BENCH_TEO, FEEDBACK_KIND_BUG, "", FEEDBACK_REJECT_BAD_LENGTH));
    CHECK(test, open_refused(BENCH_TEO, FEEDBACK_KIND_BUG, "Door\x01", FEEDBACK_REJECT_FULL));
}

static bool open_text_refused(const char *shown, const char *said, uint8_t field) {
    bench_refusal refusal = {.command = FEEDBACK_COMMAND_OPEN, .reason = FEEDBACK_REJECT_BAD_TEXT, .field = field,
                             .tool = FEEDBACK_TOOL_REQUEST_FEATURE};
    if (bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, shown, said) != EVTEST_OK) return false;
    return bench_refused_as(&refusal);
}

static void t_open_bad_text(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, open_text_refused("La\tmp", "", FEEDBACK_FIELD_TITLE));
    CHECK(test, open_text_refused("La\nmp", "", FEEDBACK_FIELD_TITLE));
    CHECK(test, open_text_refused("Door", "a\r\nb", FEEDBACK_FIELD_BODY));
    CHECK(test, open_text_refused("Door", "ab\x7f", FEEDBACK_FIELD_BODY));
    CHECK(test, open_text_refused("Door", "cut \xd0", FEEDBACK_FIELD_BODY));
    CHECK(test, open_text_refused("overlong \xc0\xaf", "", FEEDBACK_FIELD_TITLE));
    CHECK_EQ_I64(test, bench_open_request(BENCH_TEO, FEEDBACK_KIND_BUG, "\xd0\x9d\xd0\xb5", "a\tb\nc"), EVTEST_OK);
    CHECK(test, bench_only_kind(FEEDBACK_OPENED));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 2), "a\tb\nc"));
}

CTEST_SUITE("requests_open",
            {"open_emits_opened_with_the_next_id", t_open_emits_opened_with_the_next_id},
            {"title_and_body_in_one_request", t_title_and_body_in_one_request},
            {"open_malformed", t_open_malformed},
            {"open_nobody", t_open_nobody},
            {"open_bad_kind", t_open_bad_kind},
            {"open_bad_length", t_open_bad_length},
            {"open_bad_text", t_open_bad_text},
            {"open_full", t_open_full},
            {"open_checks_run_in_the_listed_order", t_open_checks_run_in_the_listed_order})
