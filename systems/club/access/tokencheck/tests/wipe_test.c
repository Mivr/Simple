#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

enum { EXTRA_BYTES = 64, FILL = 0xEE };

static struct {
    _Alignas(16) uint8_t scratch[TOKENCHECK_SCRATCH_BYTES + EXTRA_BYTES];
} g_big;
static tokencheck_result_t g_out;

static const tkfx_token_t one_per_verdict[] = {
    TKFX_OK_2048,       TKFX_OK_4096,        TKFX_HDR_CRIT,       TKFX_ALG_HS256_PEM,  TKFX_KID_129,
    TKFX_KID_UNKNOWN_BAD_ISS, TKFX_FORGED_ATTACKER, TKFX_PAYLOAD_NOT_JSON, TKFX_ISS_SLASH, TKFX_AUD_OTHER,
    TKFX_EXP_STRING,    TKFX_EMAIL_NUL,      TKFX_EMAIL_255,      TKFX_OK_8192,        TKFX_BIG_8193,
};

static bool all_bytes(const uint8_t *bytes, size_t len, uint8_t value) {
    for (size_t at = 0; at < len; at++) {
        if (bytes[at] != value) {
            return false;
        }
    }
    return true;
}

static void t_the_scratch_is_all_zero_after_every_verdict(ctest_t *t) {
    size_t wiped = 0;
    size_t count = sizeof one_per_verdict / sizeof one_per_verdict[0];
    for (size_t at = 0; at < count; at++) {
        wiped += tkfx_check_id(one_per_verdict[at]) != TOKENCHECK_E_ARG && tkfx_scratch_wiped();
    }
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_EXP + TOKENCHECK_SKEW_S), TOKENCHECK_E_EXPIRED);
    wiped += tkfx_scratch_wiped();
    CHECK_EQ_U64(t, wiped, count + 1);
}

static void t_no_token_bytes_stay_in_the_scratch(ctest_t *t) {
    core_str_t payload = tkfx_segment(TKFX_OK_2048, TKFX_PAYLOAD);
    const uint8_t *scratch = tkfx_scratch();
    size_t hits = 0;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_OK);
    for (size_t at = 0; at + strlen(tkfx_email) <= TOKENCHECK_SCRATCH_BYTES; at++) {
        hits += memcmp(scratch + at, payload.ptr, 8) == 0;
        hits += memcmp(scratch + at, tkfx_email, strlen(tkfx_email)) == 0;
    }
    CHECK_EQ_U64(t, hits, 0);
}

static void t_bytes_past_the_scratch_need_are_never_written(ctest_t *t) {
    memset(&g_big, FILL, sizeof g_big);
    CHECK_EQ_I64(t, tokencheck_run(tkfx_token(TKFX_OK_4096), tkfx_keys(), TKFX_NOW, tkfx_config(), g_big.scratch,
                                   sizeof g_big.scratch, &g_out),
                 TOKENCHECK_OK);
    CHECK(t, all_bytes(g_big.scratch, TOKENCHECK_SCRATCH_BYTES, 0));
    CHECK(t, all_bytes(g_big.scratch + TOKENCHECK_SCRATCH_BYTES, EXTRA_BYTES, FILL));
}

static void t_an_unaligned_scratch_still_verifies(ctest_t *t) {
    memset(&g_big, FILL, sizeof g_big);
    CHECK_EQ_I64(t, tokencheck_run(tkfx_token(TKFX_OK_4096), tkfx_keys(), TKFX_NOW, tkfx_config(), g_big.scratch + 1,
                                   TOKENCHECK_SCRATCH_BYTES, &g_out),
                 TOKENCHECK_OK);
    CHECK(t, all_bytes(g_big.scratch + 1, TOKENCHECK_SCRATCH_BYTES, 0));
    CHECK_EQ_I64(t, g_big.scratch[0], FILL);
}

static void t_refused_arguments_leave_the_scratch_alone(ctest_t *t) {
    memset(&g_big, FILL, sizeof g_big);
    CHECK_EQ_I64(t, tokencheck_run(tkfx_token(TKFX_OK_2048), NULL, TKFX_NOW, tkfx_config(), g_big.scratch,
                                   sizeof g_big.scratch, &g_out),
                 TOKENCHECK_E_ARG);
    CHECK_EQ_I64(t, tokencheck_run(tkfx_token(TKFX_OK_2048), tkfx_keys(), 0, tkfx_config(), g_big.scratch,
                                   sizeof g_big.scratch, &g_out),
                 TOKENCHECK_E_CLOCK);
    CHECK(t, all_bytes(g_big.scratch, sizeof g_big.scratch, FILL));
}

static void t_out_is_zeroed_first_on_every_path(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, 0), TOKENCHECK_E_CLOCK);
    CHECK(t, all_bytes((const uint8_t *)out, sizeof *out, 0));
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_ALG_NONE), TOKENCHECK_E_ALG);
    CHECK(t, all_bytes((const uint8_t *)out, sizeof *out, 0));
    memset(&g_out, FILL, sizeof g_out);
    CHECK_EQ_I64(t, tokencheck_run(tkfx_token(TKFX_OK_2048), tkfx_keys(), TKFX_NOW, NULL, g_big.scratch,
                                   sizeof g_big.scratch, &g_out),
                 TOKENCHECK_E_ARG);
    CHECK(t, all_bytes((const uint8_t *)&g_out, sizeof g_out, 0));
}

static void t_the_kid_is_reported_from_step_4a_on(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_KID_129), TOKENCHECK_E_KID_BAD);
    CHECK_EQ_U64(t, out->kid_len, 0);
    CHECK(t, all_bytes((const uint8_t *)out->kid, sizeof out->kid, 0));
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_KID_SPACE), TOKENCHECK_E_KID_BAD);
    CHECK_EQ_U64(t, out->kid_len, 0);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_FORGED_ATTACKER), TOKENCHECK_E_SIGNATURE);
    CHECK_EQ_STR(t, out->kid, tkfx_kid_2048);
    CHECK_EQ_U64(t, out->times, 0);
    CHECK_EQ_U64(t, out->email_len, 0);
}

CTEST_SUITE("tokencheck_wipe", {"the_scratch_is_all_zero_after_every_verdict", t_the_scratch_is_all_zero_after_every_verdict},
            {"no_token_bytes_stay_in_the_scratch", t_no_token_bytes_stay_in_the_scratch},
            {"bytes_past_the_scratch_need_are_never_written", t_bytes_past_the_scratch_need_are_never_written},
            {"an_unaligned_scratch_still_verifies", t_an_unaligned_scratch_still_verifies},
            {"refused_arguments_leave_the_scratch_alone", t_refused_arguments_leave_the_scratch_alone},
            {"out_is_zeroed_first_on_every_path", t_out_is_zeroed_first_on_every_path},
            {"the_kid_is_reported_from_step_4a_on", t_the_kid_is_reported_from_step_4a_on})
