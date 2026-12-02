#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { SMALL_ROOM = 64, PATTERN = 0x5A };

static credfx_template g_built;
static credfx_filled g_filled;
static char g_big_value[CRED_OUT_MAX + 2];
static char g_text[CRED_OUT_MAX + 1];
static char g_small[SMALL_ROOM];
static unsigned g_calls;

static const credfx_secret g_secrets[] = {{"API_KEY", "k3y-value", "api.example", false},
                                          {"SESSION", "sess-value", "api.example", true},
                                          {"EMPTY", "", "api.example", false},
                                          {"HUGE", g_big_value, "api.example", false}};
static const credfx_store g_store = {g_secrets, 4, "api.example"};

static core_str_t view(const char *text) {
    return credfx_view(text);
}

static core_str_t counting_lookup(const void *context, core_str_t name, bool taken) {
    g_calls++;
    return credfx_lookup(context, name, taken);
}

static cred_rc fill_built(void) {
    return credfx_fill(&g_filled, credfx_str(&g_built), &g_store);
}

static cred_rc fill_one(uint8_t kind, const char *name) {
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_LITERAL, "head:");
    credfx_text(&g_built, kind, name);
    return fill_built();
}

static bool left_zeroed(void) {
    return core_buf_len(&g_filled.buf) == 0 && credfx_zero_after(g_filled.storage, 0, sizeof g_filled.storage);
}

static void t_a_bound_secret_and_a_taken_value_are_filled(ctest_t *test) {
    CHECK(test, fill_one(CRED_SECRET, "API_KEY") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "head:k3y-value"));
    CHECK(test, fill_one(CRED_TAKEN, "SESSION") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "head:sess-value"));
}

static void t_a_missing_name_is_no_secret_and_leaves_the_output_zeroed(ctest_t *test) {
    CHECK(test, fill_one(CRED_SECRET, "ABSENT") == CRED_NO_SECRET);
    CHECK(test, left_zeroed());
    CHECK(test, fill_one(CRED_SECRET, "EMPTY") == CRED_NO_SECRET);
    CHECK(test, left_zeroed());
}

static void t_the_two_namespaces_do_not_mix(ctest_t *test) {
    CHECK(test, fill_one(CRED_TAKEN, "API_KEY") == CRED_NO_SECRET);
    CHECK(test, left_zeroed());
    CHECK(test, fill_one(CRED_SECRET, "SESSION") == CRED_NO_SECRET);
    CHECK(test, left_zeroed());
}

static void t_a_secret_bound_to_another_host_is_no_secret(ctest_t *test) {
    credfx_store elsewhere = {g_secrets, 4, "other.example"};
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_SECRET, "API_KEY");
    CHECK(test, credfx_fill(&g_filled, credfx_str(&g_built), &elsewhere) == CRED_NO_SECRET);
    CHECK(test, left_zeroed());
}

static void t_a_secret_above_4096_bytes_is_too_long(ctest_t *test) {
    memset(g_big_value, 'v', sizeof g_big_value);
    g_big_value[CRED_OUT_MAX + 1] = '\0';
    CHECK(test, fill_one(CRED_SECRET, "HUGE") == CRED_TOO_LONG);
    CHECK(test, left_zeroed());
    g_big_value[CRED_OUT_MAX] = '\0';
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_SECRET, "HUGE");
    CHECK(test, fill_built() == CRED_OK);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), CRED_OUT_MAX);
}

static void t_an_output_above_4096_bytes_is_too_long(ctest_t *test) {
    memset(g_text, 't', sizeof g_text);
    g_text[CRED_OUT_MAX - 1] = '\0';
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_LITERAL, g_text);
    credfx_text(&g_built, CRED_LITERAL, "u");
    CHECK(test, fill_built() == CRED_OK);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), CRED_OUT_MAX);
    credfx_text(&g_built, CRED_LITERAL, "w");
    CHECK(test, fill_built() == CRED_TOO_LONG);
    CHECK(test, left_zeroed());
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, g_text);
    credfx_text(&g_built, CRED_LITERAL, "uw");
    CHECK(test, fill_built() == CRED_TOO_LONG);
    CHECK(test, left_zeroed());
}

static void t_an_encoding_above_4096_bytes_is_too_long(ctest_t *test) {
    memset(g_text, 'e', sizeof g_text);
    g_text[2048] = '\0';
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_HEX_UPPER, 1, 0);
    credfx_text(&g_built, CRED_LITERAL, g_text);
    CHECK(test, fill_built() == CRED_OK);
    g_text[2048] = 'e';
    g_text[2049] = '\0';
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_HEX_UPPER, 1, 0);
    credfx_text(&g_built, CRED_LITERAL, g_text);
    CHECK(test, fill_built() == CRED_TOO_LONG);
    CHECK(test, left_zeroed());
}

static cred_rc fill_small(core_str_t template_bytes, size_t cap) {
    core_buf_t buf;
    cred_source source = credfx_source(&g_store);
    memset(g_small, PATTERN, sizeof g_small);
    (void)core_buf_init(&buf, g_small, cap);
    return cred_fill(template_bytes, &source, &buf);
}

static void t_an_output_buffer_too_small_is_too_long_and_zeroed(ctest_t *test) {
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_SECRET, "API_KEY");
    CHECK(test, fill_small(credfx_str(&g_built), 10) == CRED_OK);
    CHECK(test, memcmp(g_small, "k3y-value", 10) == 0);
    CHECK(test, fill_small(credfx_str(&g_built), 9) == CRED_TOO_LONG);
    CHECK(test, credfx_zero_after(g_small, 0, 9));
    CHECK_EQ_U64(test, (unsigned char)g_small[9], PATTERN);
    CHECK(test, fill_small(credfx_str(&g_built), 0) == CRED_TOO_LONG);
    CHECK_EQ_U64(test, (unsigned char)g_small[0], PATTERN);
}

static void t_the_work_area_counts_toward_the_room(ctest_t *test) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_TRUNCATE, 1, 2);
    credfx_op(&g_built, CRED_HMAC_SHA256, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, "key");
    credfx_text(&g_built, CRED_LITERAL, "message");
    CHECK(test, fill_small(credfx_str(&g_built), 3 + 7 + 32 + 1) == CRED_OK);
    CHECK(test, fill_small(credfx_str(&g_built), 3 + 7 + 32) == CRED_TOO_LONG);
    CHECK(test, credfx_zero_after(g_small, 0, 42));
}

static void t_earlier_content_of_the_output_is_kept(ctest_t *test) {
    cred_source source = credfx_source(&g_store);
    memset(g_filled.storage, PATTERN, sizeof g_filled.storage);
    (void)core_buf_init(&g_filled.buf, g_filled.storage, sizeof g_filled.storage);
    core_buf_put_str(&g_filled.buf, view("GET /path"));
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_SECRET, "API_KEY");
    CHECK(test, cred_fill(credfx_str(&g_built), &source, &g_filled.buf) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "GET /pathk3y-value"));
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_SECRET, "ABSENT");
    CHECK(test, cred_fill(credfx_str(&g_built), &source, &g_filled.buf) == CRED_NO_SECRET);
    CHECK(test, credfx_output_is(&g_filled, "GET /pathk3y-value"));
    CHECK(test, credfx_zero_after(g_filled.storage, 18, sizeof g_filled.storage));
}

static void t_null_arguments_are_malformed(ctest_t *test) {
    cred_source broken = {NULL, &g_store};
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_LITERAL, "x");
    CHECK(test, cred_fill(credfx_str(&g_built), &broken, NULL) == CRED_MALFORMED);
    memset(g_filled.storage, PATTERN, sizeof g_filled.storage);
    (void)core_buf_init(&g_filled.buf, g_filled.storage, sizeof g_filled.storage);
    CHECK(test, cred_fill(credfx_str(&g_built), &broken, &g_filled.buf) == CRED_MALFORMED);
    CHECK(test, left_zeroed());
    CHECK(test, cred_fill(credfx_str(&g_built), NULL, &g_filled.buf) == CRED_MALFORMED);
    CHECK(test, left_zeroed());
}

static void t_an_overflowed_output_is_too_long(ctest_t *test) {
    cred_source source = credfx_source(&g_store);
    (void)core_buf_init(&g_filled.buf, g_filled.storage, sizeof g_filled.storage);
    core_buf_put(&g_filled.buf, NULL, 1);
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_LITERAL, "x");
    CHECK(test, cred_fill(credfx_str(&g_built), &source, &g_filled.buf) == CRED_TOO_LONG);
    CHECK(test, left_zeroed());
}

static void t_a_malformed_template_asks_for_no_secret(ctest_t *test) {
    cred_source source = {counting_lookup, &g_store};
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_SECRET, "API_KEY");
    credfx_op(&g_built, CRED_BASE64, 1, 0);
    g_calls = 0;
    memset(g_filled.storage, PATTERN, sizeof g_filled.storage);
    (void)core_buf_init(&g_filled.buf, g_filled.storage, sizeof g_filled.storage);
    CHECK(test, cred_fill(credfx_str(&g_built), &source, &g_filled.buf) == CRED_MALFORMED);
    CHECK_EQ_U64(test, g_calls, 0);
    CHECK(test, left_zeroed());
}

static void t_lookups_follow_the_template_and_stop_at_the_first_missing(ctest_t *test) {
    cred_source source = {counting_lookup, &g_store};
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_SECRET, "API_KEY");
    credfx_text(&g_built, CRED_SECRET, "ABSENT");
    credfx_text(&g_built, CRED_TAKEN, "SESSION");
    g_calls = 0;
    (void)core_buf_init(&g_filled.buf, g_filled.storage, sizeof g_filled.storage);
    CHECK(test, cred_fill(credfx_str(&g_built), &source, &g_filled.buf) == CRED_NO_SECRET);
    CHECK_EQ_U64(test, g_calls, 2);
    CHECK(test, left_zeroed());
}

static void t_an_empty_template_fills_nothing(ctest_t *test) {
    credfx_clear(&g_built);
    CHECK(test, fill_built() == CRED_OK);
    CHECK(test, left_zeroed());
}

CTEST_SUITE("cred_fill", {"a_bound_secret_and_a_taken_value_are_filled", t_a_bound_secret_and_a_taken_value_are_filled},
            {"a_missing_name_is_no_secret_and_leaves_the_output_zeroed",
             t_a_missing_name_is_no_secret_and_leaves_the_output_zeroed},
            {"the_two_namespaces_do_not_mix", t_the_two_namespaces_do_not_mix},
            {"a_secret_bound_to_another_host_is_no_secret", t_a_secret_bound_to_another_host_is_no_secret},
            {"a_secret_above_4096_bytes_is_too_long", t_a_secret_above_4096_bytes_is_too_long},
            {"an_output_above_4096_bytes_is_too_long", t_an_output_above_4096_bytes_is_too_long},
            {"an_encoding_above_4096_bytes_is_too_long", t_an_encoding_above_4096_bytes_is_too_long},
            {"an_output_buffer_too_small_is_too_long_and_zeroed", t_an_output_buffer_too_small_is_too_long_and_zeroed},
            {"the_work_area_counts_toward_the_room", t_the_work_area_counts_toward_the_room},
            {"earlier_content_of_the_output_is_kept", t_earlier_content_of_the_output_is_kept},
            {"null_arguments_are_malformed", t_null_arguments_are_malformed},
            {"an_overflowed_output_is_too_long", t_an_overflowed_output_is_too_long},
            {"a_malformed_template_asks_for_no_secret", t_a_malformed_template_asks_for_no_secret},
            {"lookups_follow_the_template_and_stop_at_the_first_missing",
             t_lookups_follow_the_template_and_stop_at_the_first_missing},
            {"an_empty_template_fills_nothing", t_an_empty_template_fills_nothing})
