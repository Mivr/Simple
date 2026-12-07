#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

enum { PROBE_BYTES = 384, PROBE_DEPTH = 10, SECRET_COUNT = 5 };

static const char FILE_TEXT[] = "ALPHA_TOKEN=alpha-token-0123456789-wxyz\nALPHA_TOKEN_HOSTS=alpha.example\n"
                                "CLIENT_ID=client-one\nCLIENT_ID_HOSTS=alpha.example\n"
                                "CLIENT_SECRET=s3cr3t-two-x\nCLIENT_SECRET_HOSTS=alpha.example\n"
                                "ACCESS_LOCAL=local-only-value-12345\n";

static const char *const SECRET_VALUES[SECRET_COUNT] = {"alpha-token-0123456789-wxyz", "client-one", "s3cr3t-two-x",
                                                        "captured-token-777777", "Y2xpZW50LW9uZTpzM2NyM3QtdHdvLXg="};

static fx_template auth_part;
static fx_template rules_part;
static const char *probe_needle;

const char *__asan_default_options(void);

const char *__asan_default_options(void) {
    return "detect_stack_use_after_return=0";
}

static bool area_holds(const volatile unsigned char *area) {
    size_t run = CRED_ECHO_MIN;
    size_t len = probe_needle == NULL ? 0 : strlen(probe_needle);
    for (size_t start = 0; start + run <= len; start++) {
        for (size_t offset = 0; offset + run <= PROBE_BYTES; offset++) {
            size_t matched = 0;
            while (matched < run && area[offset + matched] == (unsigned char)probe_needle[start + matched]) matched++;
            if (matched == run) return true;
        }
    }
    return false;
}

static bool probe_level(uint32_t depth);

static bool (*volatile probe_next)(uint32_t depth) = probe_level;

static bool probe_level(uint32_t depth) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = depth + 1u < PROBE_DEPTH ? probe_next(depth + 1u) : false;
    if (probe_needle == NULL) {
        for (size_t index = 0; index < PROBE_BYTES; index++) area[index] = 0;
        return deeper;
    }
    return area_holds(area) || deeper;
}

static bool stack_holds(const char *needle) {
    probe_needle = needle;
    return probe_next(0);
}

static void scrub(void) {
    probe_needle = NULL;
    (void)probe_next(0);
}

static void plant(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    for (size_t index = 0; index < PROBE_BYTES; index++) area[index] = 0;
    for (size_t index = 0; needle[index] != '\0'; index++) area[PROBE_BYTES / 2 + index] = (unsigned char)needle[index];
}

static void (*volatile plant_now)(const char *needle) = plant;

static bool nothing_left(void) {
    for (uint32_t index = 0; index < SECRET_COUNT; index++) {
        core_str_t value = https_fx_text(SECRET_VALUES[index]);
        if (fx_driver_holds(value) || fx_logged(value) || stack_holds(SECRET_VALUES[index])) return false;
    }
    return fx_index_zero() && fx_work_zero();
}

static core_str_t basic_form(void) {
    fx_template_begin(&auth_part);
    cred_open(&auth_part.writer, CRED_GROUP, 0);
    cred_put_literal(&auth_part.writer, https_fx_text("Basic "));
    cred_open(&auth_part.writer, CRED_BASE64, 0);
    cred_open(&auth_part.writer, CRED_GROUP, 0);
    cred_put_name(&auth_part.writer, CRED_SECRET, https_fx_text("CLIENT_ID"));
    cred_put_literal(&auth_part.writer, https_fx_text(":"));
    cred_put_name(&auth_part.writer, CRED_SECRET, https_fx_text("CLIENT_SECRET"));
    for (uint32_t index = 0; index < 3; index++) cred_close(&auth_part.writer);
    return fx_template_end(&auth_part);
}

static bool turn_leaves_nothing(const fx_call *call, const char *answer) {
    fx_script script = fx_ok(200, answer);
    scrub();
    return https_fx_serve(call, &script) && nothing_left();
}

static void t_the_probe_finds_bytes_a_function_leaves_behind(ctest_t *test) {
    scrub();
    CHECK(test, !stack_holds(SECRET_VALUES[0]));
    plant_now(SECRET_VALUES[0]);
    CHECK(test, stack_holds(SECRET_VALUES[0]));
    scrub();
    CHECK(test, !stack_holds(SECRET_VALUES[0]));
}

static bool fill_failure_leaves_nothing(fx_call *call) {
    call->auth = fx_secret(&auth_part, "MISSING");
    return turn_leaves_nothing(call, "{}") && fx_answer_is(FIRST, HTTPS_NO_SECRET, 0);
}

static bool exchange_leaves_nothing(fx_call *call) {
    call->auth = basic_form();
    if (!turn_leaves_nothing(call, "{\"ok\":true}") || !fx_answer_is(FIRST, HTTPS_ANSWERED, 1)) return false;
    return core_str_eq(fx_wire.authorization, https_fx_text("Basic Y2xpZW50LW9uZTpzM2NyM3QtdHdvLXg="));
}

static bool hit_leaves_nothing(fx_call *call) {
    return turn_leaves_nothing(call, "{\"echo\":\"ZW50LW9uZTpz\"}") && fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1);
}

static bool capture_leaves_nothing(fx_call *call) {
    fx_template_begin(&rules_part);
    cred_put_name(&rules_part.writer, CRED_TAKEN, https_fx_text("access_token"));
    call->capture = fx_template_end(&rules_part);
    if (!turn_leaves_nothing(call, "{\"access_token\":\"captured-token-777777\"}")) return false;
    if (https_fx_answer(FIRST)->captured != 1) return false;
    call->capture = (core_str_t){NULL, 0};
    call->auth = fx_taken(&auth_part, "access_token");
    return turn_leaves_nothing(call, "{\"echo\":\"tured-token\"}") && fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1);
}

static void t_no_secret_byte_outside_the_store_after_a_turn(ctest_t *test) {
    fx_call call;
    CHECK(test, fx_start_with(FILE_TEXT));
    call = fx_get("alpha.example", 1);
    CHECK(test, fill_failure_leaves_nothing(&call));
    CHECK(test, exchange_leaves_nothing(&call));
    CHECK(test, hit_leaves_nothing(&call));
    CHECK(test, capture_leaves_nothing(&call));
    CHECK(test, !fx_driver_holds(https_fx_text("local-only-value-12345")));
    CHECK(test, !fx_logged(https_fx_text("local-only-value-12345")));
}

CTEST_SUITE("https_wipe",
            {"the_probe_finds_bytes_a_function_leaves_behind", t_the_probe_finds_bytes_a_function_leaves_behind},
            {"no_secret_byte_outside_the_store_after_a_turn", t_no_secret_byte_outside_the_store_after_a_turn})
