#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/tokencheck/tests/edgefx.h"

enum { EXTRA_BYTES = 64, FILL = 0xEE, PROBE_BYTES = 8 };

static struct {
    _Alignas(16) uint8_t scratch[EDGETOKEN_SCRATCH_BYTES + EXTRA_BYTES];
} g_big;
static edgetoken_result_t g_out;

static const edgefx_token_t one_per_verdict[] = {
    EDGEFX_OK_2048,       EDGEFX_OK_4096,         EDGEFX_HDR_CRIT,       EDGEFX_ALG_HS256_PEM, EDGEFX_KID_129,
    EDGEFX_KID_UNKNOWN_BAD_ISS, EDGEFX_FORGED_ATTACKER, EDGEFX_PAYLOAD_NOT_JSON, EDGEFX_ISS_SLASH, EDGEFX_AUD_OTHER,
    EDGEFX_EXP_STRING,    EDGEFX_EMAIL_NUL,       EDGEFX_EMAIL_255,      EDGEFX_OK_8192,       EDGEFX_BIG_8193,
};

static edgetoken_verdict_t run_big(edgefx_token_t token, const signin_store *keys, size_t skip, size_t cap) {
    edgetoken_input_t input = {edgefx_token(token), keys, edgefx_config(), EDGEFX_NOW};
    return edgetoken_run(&input, g_big.scratch + skip, cap, &g_out);
}

static void t_the_scratch_is_all_zero_after_every_verdict(ctest_t *test) {
    size_t wiped = 0;
    size_t count = sizeof one_per_verdict / sizeof one_per_verdict[0];
    for (size_t index = 0; index < count; index++) {
        wiped += edgefx_check_id(one_per_verdict[index]) != EDGETOKEN_E_ARG && edgefx_scratch_wiped();
    }
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_EXP + EDGETOKEN_SKEW_S), EDGETOKEN_E_EXPIRED);
    wiped += edgefx_scratch_wiped();
    edgefx_keys()->store.n_keys = 0;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    wiped += edgefx_scratch_wiped();
    CHECK_EQ_U64(test, wiped, count + 2);
}

static void t_no_token_bytes_stay_in_the_scratch(ctest_t *test) {
    core_str_t payload = edgefx_segment(EDGEFX_OK_2048, EDGEFX_PAYLOAD);
    const uint8_t *scratch = edgefx_scratch();
    size_t hits = 0;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
    for (size_t index = 0; index + strlen(edgefx_email) <= EDGETOKEN_SCRATCH_BYTES; index++) {
        hits += memcmp(scratch + index, payload.ptr, PROBE_BYTES) == 0;
        hits += memcmp(scratch + index, edgefx_email, strlen(edgefx_email)) == 0;
    }
    CHECK_EQ_U64(test, hits, 0);
}

static void t_bytes_past_the_scratch_need_are_never_written(ctest_t *test) {
    memset(&g_big, FILL, sizeof g_big);
    CHECK_EQ_I64(test, run_big(EDGEFX_OK_4096, edgefx_keys(), 0, sizeof g_big.scratch), EDGETOKEN_OK);
    CHECK(test, edgefx_all_bytes(g_big.scratch, EDGETOKEN_SCRATCH_BYTES, 0));
    CHECK(test, edgefx_all_bytes(g_big.scratch + EDGETOKEN_SCRATCH_BYTES, EXTRA_BYTES, FILL));
}

static void t_an_unaligned_scratch_still_verifies(ctest_t *test) {
    memset(&g_big, FILL, sizeof g_big);
    CHECK_EQ_I64(test, run_big(EDGEFX_OK_4096, edgefx_keys(), 1, EDGETOKEN_SCRATCH_BYTES), EDGETOKEN_OK);
    CHECK(test, edgefx_all_bytes(g_big.scratch + 1, EDGETOKEN_SCRATCH_BYTES, 0));
    CHECK_EQ_I64(test, g_big.scratch[0], FILL);
}

static void t_refused_arguments_and_an_unsynced_clock_leave_the_scratch_alone(ctest_t *test) {
    edgetoken_input_t input = {edgefx_token(EDGEFX_OK_2048), edgefx_keys(), edgefx_config(), 0};
    memset(&g_big, FILL, sizeof g_big);
    CHECK_EQ_I64(test, run_big(EDGEFX_OK_2048, NULL, 0, sizeof g_big.scratch), EDGETOKEN_E_ARG);
    CHECK_EQ_I64(test, edgetoken_run(&input, g_big.scratch, sizeof g_big.scratch, &g_out), EDGETOKEN_E_CLOCK);
    CHECK(test, edgefx_all_bytes(g_big.scratch, sizeof g_big.scratch, FILL));
}

static void t_out_is_zeroed_first_on_every_path(ctest_t *test) {
    const edgetoken_result_t *out = edgefx_result();
    edgetoken_input_t input = {edgefx_token(EDGEFX_OK_2048), edgefx_keys(), NULL, EDGEFX_NOW};
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, 0), EDGETOKEN_E_CLOCK);
    CHECK(test, edgefx_all_bytes(out, sizeof *out, 0));
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_ALG_NONE), EDGETOKEN_E_ALG);
    CHECK(test, edgefx_all_bytes(out, sizeof *out, 0));
    memset(&g_out, FILL, sizeof g_out);
    CHECK_EQ_I64(test, edgetoken_run(&input, g_big.scratch, sizeof g_big.scratch, &g_out), EDGETOKEN_E_ARG);
    CHECK(test, edgefx_all_bytes(&g_out, sizeof g_out, 0));
    memset(&g_out, FILL, sizeof g_out);
    CHECK_EQ_I64(test, edgetoken_run(NULL, g_big.scratch, sizeof g_big.scratch, &g_out), EDGETOKEN_E_ARG);
    CHECK(test, edgefx_all_bytes(&g_out, sizeof g_out, 0));
}

static void t_the_kid_is_reported_from_step_4_on(ctest_t *test) {
    const edgetoken_result_t *out = edgefx_result();
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_129), EDGETOKEN_E_KID_BAD);
    CHECK_EQ_U64(test, out->kid_len, 0);
    CHECK(test, edgefx_all_bytes(out->kid, sizeof out->kid, 0));
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_FORGED_ATTACKER), EDGETOKEN_E_SIGNATURE);
    CHECK_EQ_STR(test, out->kid, edgefx_kid_2048);
    CHECK_EQ_U64(test, out->times, 0);
    CHECK_EQ_U64(test, out->email_len, 0);
}

CTEST_SUITE("edgetoken_wipe", {"the_scratch_is_all_zero_after_every_verdict", t_the_scratch_is_all_zero_after_every_verdict},
            {"no_token_bytes_stay_in_the_scratch", t_no_token_bytes_stay_in_the_scratch},
            {"bytes_past_the_scratch_need_are_never_written", t_bytes_past_the_scratch_need_are_never_written},
            {"an_unaligned_scratch_still_verifies", t_an_unaligned_scratch_still_verifies},
            {"refused_arguments_and_an_unsynced_clock_leave_the_scratch_alone",
             t_refused_arguments_and_an_unsynced_clock_leave_the_scratch_alone},
            {"out_is_zeroed_first_on_every_path", t_out_is_zeroed_first_on_every_path},
            {"the_kid_is_reported_from_step_4_on", t_the_kid_is_reported_from_step_4_on})
