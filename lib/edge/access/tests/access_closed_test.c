#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"

enum {
    WORK_NEED = 38959,
    CANARY = 0x5A,
    CANARY_BYTES = 64,
    BIG_BYTES = EDGEKIT_EVENT_BYTES + CANARY_BYTES,
    CASES = 2048,
    ENFORCE = EDGEKIT_MODE_ENFORCE,
    LOG = EDGEKIT_MODE_LOG,
    BODY_AT_CAP_EVENT = HTTP_RECEIVED_BYTES + 4 + 8 + 15 + 61440
};

static unsigned char g_big[BIG_BYTES];
static edgekit_outcome g_outcome;
static edgekit_case g_cases[CASES];

static bool prepare(const char *form, edgekit_token token, uint8_t mode) {
    edgekit_case item = edgekit_named(form, token, EDGEKIT_NORMAL, mode);
    memset(g_big, CANARY, sizeof g_big);
    return edgekit_build_case(&item);
}

static edge_rc run_into(uint32_t capacity) {
    edge_out out = {g_big, capacity, 0};
    edge_rc returned = edge_access_frame(edgekit_config(), edgekit_frame(), edgekit_conn, &out);
    (void)edgekit_read(g_big, out.len, returned, &g_outcome);
    return returned;
}

static bool canary_from(size_t start, size_t len) {
    for (size_t index = start; index < start + len && index < sizeof g_big; index++) {
        if (g_big[index] != CANARY) {
            return false;
        }
    }
    return true;
}

static bool nothing_left(size_t start, size_t end) {
    for (size_t index = start; index < end && index < sizeof g_big; index++) {
        if (g_big[index] != CANARY && g_big[index] != 0) {
            return false;
        }
    }
    return true;
}

static bool failed_as_500(void) {
    return g_outcome.returned == EDGE_REFUSED && g_outcome.len == HTTP_REFUSED_BYTES && g_outcome.refused.status == 500 &&
           g_outcome.refused.reason == HTTP_REFUSED_FRAME && edgekit_zero(edgekit_frame()->bytes, EDGEKIT_READ_BYTES);
}

static void t_a_memory_too_small_for_the_failure_is_left_alone(ctest_t *test) {
    static const uint32_t small[] = {0, 1, HTTP_REFUSED_BYTES - 1};
    for (size_t index = 0; index < sizeof small / sizeof small[0]; index++) {
        CHECK(test, prepare("post_mcp", EDGEKIT_PERSON, ENFORCE));
        CHECK_EQ_U64(test, run_into(small[index]), EDGE_REFUSED);
        CHECK(test, canary_from(0, CANARY_BYTES) && g_outcome.len == 0);
        CHECK(test, edgekit_zero(edgekit_frame()->bytes, EDGEKIT_READ_BYTES));
    }
}

static void t_the_work_size_is_enough_and_a_byte_less_fails(ctest_t *test) {
    CHECK(test, prepare("post_mcp", EDGEKIT_PERSON, ENFORCE));
    CHECK_EQ_U64(test, run_into(HTTP_REFUSED_BYTES), EDGE_REFUSED);
    CHECK(test, failed_as_500() && canary_from(HTTP_REFUSED_BYTES, CANARY_BYTES));
    CHECK(test, prepare("post_mcp", EDGEKIT_PERSON, ENFORCE));
    CHECK_EQ_U64(test, run_into(WORK_NEED - 1), EDGE_REFUSED);
    CHECK(test, failed_as_500() && canary_from(WORK_NEED - 1, CANARY_BYTES));
    CHECK(test, prepare("post_mcp", EDGEKIT_PERSON, ENFORCE));
    CHECK_EQ_U64(test, run_into(WORK_NEED), EDGE_RECEIVED);
    CHECK(test, canary_from(WORK_NEED, CANARY_BYTES) && nothing_left(g_outcome.len, WORK_NEED));
}

static void t_an_event_larger_than_the_work_memory_fails_closed(ctest_t *test) {
    CHECK(test, prepare("body_at_cap", EDGEKIT_PERSON, ENFORCE));
    CHECK_EQ_U64(test, run_into(BODY_AT_CAP_EVENT), EDGE_RECEIVED);
    CHECK_EQ_U64(test, g_outcome.len, BODY_AT_CAP_EVENT);
    CHECK(test, canary_from(BODY_AT_CAP_EVENT, CANARY_BYTES));
    CHECK(test, prepare("body_at_cap", EDGEKIT_PERSON, ENFORCE));
    CHECK_EQ_U64(test, run_into(BODY_AT_CAP_EVENT - 1), EDGE_REFUSED);
    CHECK(test, failed_as_500());
    CHECK(test, canary_from(BODY_AT_CAP_EVENT - 1, CANARY_BYTES));
    CHECK(test, nothing_left(HTTP_REFUSED_BYTES, BODY_AT_CAP_EVENT - 1));
}

static void t_bad_arguments_refuse_and_wipe_the_frame(ctest_t *test) {
    edge_frame *frame = edgekit_frame();
    edge_out out = {g_big, sizeof g_big, 0};
    CHECK(test, prepare("post_mcp", EDGEKIT_PERSON, ENFORCE));
    CHECK_EQ_U64(test, edge_access_frame(edgekit_config(), frame, 1, NULL), EDGE_REFUSED);
    CHECK(test, edgekit_zero(frame->bytes, EDGEKIT_READ_BYTES));
    CHECK(test, prepare("post_mcp", EDGEKIT_PERSON, ENFORCE));
    CHECK_EQ_U64(test, edge_access_frame(edgekit_config(), frame, 1, &(edge_out){NULL, 100, 0}), EDGE_REFUSED);
    CHECK(test, edgekit_zero(frame->bytes, EDGEKIT_READ_BYTES));
    CHECK(test, prepare("post_mcp", EDGEKIT_PERSON, ENFORCE));
    CHECK_EQ_U64(test, edge_access_frame(NULL, frame, 1, &out), EDGE_REFUSED);
    CHECK(test, edgekit_zero(frame->bytes, EDGEKIT_READ_BYTES) && out.len == HTTP_REFUSED_BYTES);
    CHECK_EQ_U64(test, edge_access_frame(edgekit_config(), NULL, 1, &out), EDGE_REFUSED);
    CHECK_EQ_U64(test, out.len, HTTP_REFUSED_BYTES);
    CHECK(test, prepare("post_mcp", EDGEKIT_PERSON, ENFORCE));
    frame->len = frame->capacity + 1;
    CHECK_EQ_U64(test, edge_access_frame(edgekit_config(), frame, 1, &out), EDGE_REFUSED);
    CHECK(test, edgekit_zero(frame->bytes, EDGEKIT_READ_BYTES));
    frame->capacity = 0;
    frame->len = 0;
    CHECK_EQ_U64(test, edge_access_frame(edgekit_config(), frame, 1, &out), EDGE_REFUSED);
    frame->bytes = NULL;
    CHECK_EQ_U64(test, edge_access_frame(edgekit_config(), frame, 1, &out), EDGE_REFUSED);
    CHECK_EQ_U64(test, out.len, HTTP_REFUSED_BYTES);
}

static void t_a_block_never_reads_as_a_pass_after_a_failure(ctest_t *test) {
    http_received pass = {.check = {.present = 1, .checked = 1, .mode = 1, .identity = 1}, .verb = 1};
    CHECK(test, prepare("body_at_cap", EDGEKIT_PERSON, ENFORCE));
    memcpy(g_big, &pass, sizeof pass);
    CHECK_EQ_U64(test, run_into(BODY_AT_CAP_EVENT - 1), EDGE_REFUSED);
    CHECK(test, edgekit_zero((const unsigned char *)&g_outcome.refused.check, sizeof g_outcome.refused.check));
    CHECK(test, prepare("no_host", EDGEKIT_PERSON, ENFORCE));
    memcpy(g_big, &pass, sizeof pass);
    CHECK_EQ_U64(test, run_into(EDGEKIT_EVENT_BYTES), EDGE_REFUSED);
    CHECK(test, edgekit_zero((const unsigned char *)&g_outcome.refused.check, sizeof g_outcome.refused.check));
    CHECK(test, prepare("cut", EDGEKIT_PERSON, ENFORCE));
    CHECK_EQ_U64(test, run_into(EDGEKIT_EVENT_BYTES), EDGE_NEED_MORE);
    CHECK_EQ_U64(test, g_outcome.len, 0);
}

static bool claim_rules_hold(const edgekit_outcome *outcome) {
    const caller_check *check = &outcome->check;
    if (outcome->email.len > 0 && outcome->claim.len > 0) {
        return false;
    }
    if (outcome->email.len > 0 && (check->verdict != 0 || check->identity != 1 || check->checked != 1)) {
        return false;
    }
    return outcome->claim.len == 0 || (check->mode == LOG && check->verdict != 0 && check->checked == 1);
}

static bool pass_earned(const edgekit_outcome *outcome) {
    const caller_check *check = &outcome->check;
    bool kind = outcome->admission.kind == CALLER_ADMIT_EMAIL || outcome->admission.kind == CALLER_ADMIT_SERVICE;
    if (!kind) {
        return true;
    }
    if (check->mode == ENFORCE) {
        return check->checked == 1 && check->verdict == 0 && (check->identity == 1 || check->identity == 2);
    }
    return check->checked == 1 && ((check->verdict == 0 && check->identity == 1) || outcome->claim.len > 0);
}

static void t_an_email_and_a_claim_never_share_and_no_pass_is_unearned(ctest_t *test) {
    size_t count = edgekit_token_cases(g_cases, CASES);
    size_t passes = 0;
    for (size_t index = 0; index < count; index++) {
        CHECK(test, edgekit_run_case(&g_cases[index], &g_outcome));
        CHECK(test, claim_rules_hold(&g_outcome));
        CHECK(test, pass_earned(&g_outcome));
        passes += g_outcome.admission.kind == CALLER_ADMIT_EMAIL || g_outcome.admission.kind == CALLER_ADMIT_SERVICE;
    }
    CHECK(test, passes > 0);
}

CTEST_SUITE("access_closed",
            {"a_memory_too_small_for_the_failure_is_left_alone", t_a_memory_too_small_for_the_failure_is_left_alone},
            {"the_work_size_is_enough_and_a_byte_less_fails",
             t_the_work_size_is_enough_and_a_byte_less_fails},
            {"an_event_larger_than_the_work_memory_fails_closed", t_an_event_larger_than_the_work_memory_fails_closed},
            {"bad_arguments_refuse_and_wipe_the_frame", t_bad_arguments_refuse_and_wipe_the_frame},
            {"a_block_never_reads_as_a_pass_after_a_failure", t_a_block_never_reads_as_a_pass_after_a_failure},
            {"an_email_and_a_claim_never_share_and_no_pass_is_unearned",
             t_an_email_and_a_claim_never_share_and_no_pass_is_unearned})
