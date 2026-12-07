#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { NAMES = 9, SIGNATURE_BYTES = 64 };

typedef struct span_want {
    uint32_t start;
    uint32_t bytes;
} span_want;

static const char *const g_names[NAMES] = {"VIVA_ACCOUNT_CLIENT_ID", "VIVA_ACCOUNT_CLIENT_SECRET", "access_token",
                                           "ICASH_SECRET",           "ICASH_WAREHOUSE",            "ICASH_KEY",
                                           "ICASH_USER",             "data.session_id",            "D1_MANAGE_KEY"};
static const bool g_taken[NAMES] = {false, false, true, false, false, false, false, true, false};
static const char *const g_first[NAMES] = {
    "abcdefghijkl", "mnopqrstuvwx", "Tok3nValueAb", "s3cretvalue1", "wh41", "keyone7", "user01", "Ses1onValue1",
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"};
static const char *const g_second[NAMES] = {
    "nopqrstuvwxy", "zabcdefghijk", "Upl4oWbmvfBc", "t4dsfuwbmvf2", "xi52", "lfzpof8", "vtfs12", "Tft2poWbmvf2",
    "123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0"};

static credfx_template g_built;
static credfx_filled g_one;
static credfx_filled g_two;

static void store_of(credfx_secret *secrets, const char *const *values) {
    for (size_t index = 0; index < NAMES; index++) {
        secrets[index] = (credfx_secret){g_names[index], values[index], "host.example", g_taken[index]};
    }
}

static bool fill_both(void) {
    static credfx_secret first[NAMES];
    static credfx_secret second[NAMES];
    credfx_store one = {first, NAMES, "host.example"};
    credfx_store two = {second, NAMES, "host.example"};
    store_of(first, g_first);
    store_of(second, g_second);
    if (credfx_fill(&g_one, credfx_str(&g_built), &one) != CRED_OK) {
        return false;
    }
    return credfx_fill(&g_two, credfx_str(&g_built), &two) == CRED_OK;
}

static bool differs_at(size_t offset) {
    return g_one.storage[offset] != g_two.storage[offset];
}

static bool span_has_difference(uint8_t which) {
    uint32_t start = g_one.filled.span_start[which];
    for (uint32_t offset = start; offset < start + g_one.filled.span_bytes[which]; offset++) {
        if (differs_at(offset)) {
            return true;
        }
    }
    return false;
}

static bool every_span_holds_a_difference(void) {
    for (uint8_t which = 0; which < g_one.filled.spans; which++) {
        if (!span_has_difference(which)) {
            return false;
        }
    }
    return g_one.filled.spans > 0;
}

static bool spans_cover_the_secrets(void) {
    return fill_both() && credfx_spans_inside(&g_one) && credfx_spans_cover(&g_one, &g_two) &&
           every_span_holds_a_difference();
}

static bool has_span(uint32_t start, uint32_t bytes) {
    for (uint8_t which = 0; which < g_one.filled.spans; which++) {
        if (g_one.filled.span_start[which] == start && g_one.filled.span_bytes[which] == bytes) {
            return true;
        }
    }
    return false;
}

static bool spans_are(const span_want *wanted, uint8_t count) {
    if (g_one.filled.spans != count) {
        return false;
    }
    for (uint8_t index = 0; index < count; index++) {
        if (!has_span(wanted[index].start, wanted[index].bytes)) {
            return false;
        }
    }
    return true;
}

static void build_basic(void) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, "Basic ");
    credfx_op(&g_built, CRED_BASE64, 1, 0);
    credfx_op(&g_built, CRED_GROUP, 3, 0);
    credfx_text(&g_built, CRED_SECRET, "VIVA_ACCOUNT_CLIENT_ID");
    credfx_text(&g_built, CRED_LITERAL, ":");
    credfx_text(&g_built, CRED_SECRET, "VIVA_ACCOUNT_CLIENT_SECRET");
}

static void build_bearer(void) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, "Bearer ");
    credfx_text(&g_built, CRED_TAKEN, "access_token");
}

static void add_signature(void) {
    credfx_op(&g_built, CRED_HEX_UPPER, 1, 0);
    credfx_op(&g_built, CRED_HMAC_SHA256, 2, 0);
    credfx_text(&g_built, CRED_SECRET, "ICASH_SECRET");
    credfx_op(&g_built, CRED_GROUP, 3, 0);
    credfx_text(&g_built, CRED_LITERAL, "1764000123");
    credfx_text(&g_built, CRED_SECRET, "ICASH_WAREHOUSE");
    credfx_text(&g_built, CRED_SECRET, "ICASH_KEY");
}

static void add_percent(const char *literal, uint8_t kind, const char *name) {
    credfx_text(&g_built, CRED_LITERAL, literal);
    credfx_op(&g_built, CRED_PERCENT, 1, 0);
    credfx_text(&g_built, kind, name);
}

static void build_icash_body(void) {
    credfx_clear(&g_built);
    add_percent("api_key=", CRED_SECRET, "ICASH_KEY");
    credfx_text(&g_built, CRED_LITERAL, "&nonce=1764000123&signature=");
    add_signature();
    add_percent("&WareHouseID=", CRED_SECRET, "ICASH_WAREHOUSE");
    add_percent("&UserID=", CRED_SECRET, "ICASH_USER");
    add_percent("&ses=", CRED_TAKEN, "data.session_id");
}

static void add_manage_token(void) {
    credfx_op(&g_built, CRED_JSON_STRING, 1, 0);
    credfx_op(&g_built, CRED_BASE64URL, 1, 0);
    credfx_op(&g_built, CRED_TRUNCATE, 1, 18);
    credfx_op(&g_built, CRED_HMAC_SHA256, 2, 0);
    credfx_op(&g_built, CRED_HEX_DECODE, 1, 0);
    credfx_text(&g_built, CRED_SECRET, "D1_MANAGE_KEY");
    credfx_text(&g_built, CRED_LITERAL, "3f2a6c1e-8d4b-4e7a-9c5d-1a2b3c4d5e6f");
}

static void build_manage_body(void) {
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_LITERAL, "{\"params\":[\"x\",");
    add_manage_token();
    credfx_text(&g_built, CRED_LITERAL, ",\"en\"]}");
}

static void build_mixed(void) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, 4, 0);
    credfx_text(&g_built, CRED_LITERAL, "<");
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_op(&g_built, CRED_JSON_STRING, 1, 0);
    credfx_text(&g_built, CRED_SECRET, "ICASH_KEY");
    credfx_op(&g_built, CRED_TRUNCATE, 1, 3);
    credfx_text(&g_built, CRED_SECRET, "ICASH_USER");
    credfx_op(&g_built, CRED_BASE64URL, 1, 0);
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, "pad");
    credfx_text(&g_built, CRED_SECRET, "ICASH_WAREHOUSE");
    credfx_text(&g_built, CRED_LITERAL, ">");
}

static void t_the_basic_value_and_its_base64_part_are_spans(ctest_t *test) {
    static const span_want wanted[] = {{0, 42}, {6, 36}};
    build_basic();
    CHECK(test, spans_cover_the_secrets());
    CHECK(test, spans_are(wanted, 2));
}

static void t_the_bearer_value_and_its_token_are_spans(ctest_t *test) {
    static const span_want wanted[] = {{0, 19}, {7, 12}};
    build_bearer();
    CHECK(test, spans_cover_the_secrets());
    CHECK(test, spans_are(wanted, 2));
}

static void t_the_signature_is_one_span(ctest_t *test) {
    static const span_want wanted[] = {{0, SIGNATURE_BYTES}};
    credfx_clear(&g_built);
    add_signature();
    CHECK(test, spans_cover_the_secrets());
    CHECK(test, spans_are(wanted, 1));
}

static void t_each_encoded_field_of_the_icash_body_is_a_span(ctest_t *test) {
    static const span_want wanted[] = {{8, 7}, {43, SIGNATURE_BYTES}, {120, 4}, {132, 6}, {143, 12}};
    build_icash_body();
    CHECK(test, spans_cover_the_secrets());
    CHECK(test, spans_are(wanted, 5));
    CHECK(test, core_buf_len(&g_one.buf) == 155);
}

static void t_the_manage_token_in_its_body_is_one_span(ctest_t *test) {
    static const span_want wanted[] = {{15, 26}};
    build_manage_body();
    CHECK(test, spans_cover_the_secrets());
    CHECK(test, spans_are(wanted, 1));
}

static void t_spans_stop_at_the_first_operation_that_is_not_a_group(ctest_t *test) {
    static const span_want wanted[] = {{0, 24}, {1, 12}, {1, 9}, {10, 3}, {13, 10}};
    build_mixed();
    CHECK(test, spans_cover_the_secrets());
    CHECK(test, spans_are(wanted, 5));
    CHECK(test, credfx_output_is(&g_one, "<\"keyone7\"usecGFkd2g0MQ>"));
}

static void t_literals_alone_have_no_span(ctest_t *test) {
    credfx_store store = {NULL, 0, "host.example"};
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, "plain");
    credfx_op(&g_built, CRED_BASE64, 1, 0);
    credfx_text(&g_built, CRED_LITERAL, "text");
    CHECK(test, credfx_fill(&g_one, credfx_str(&g_built), &store) == CRED_OK);
    CHECK_EQ_U64(test, g_one.filled.spans, 0);
    credfx_clear(&g_built);
    CHECK(test, credfx_fill(&g_one, credfx_str(&g_built), &store) == CRED_OK);
    CHECK_EQ_U64(test, g_one.filled.spans, 0);
}

static void t_a_failed_fill_has_no_span(ctest_t *test) {
    static credfx_secret secrets[NAMES];
    credfx_store store = {secrets, NAMES, "host.example"};
    store_of(secrets, g_first);
    build_basic();
    CHECK(test, credfx_fill(&g_one, credfx_str(&g_built), &store) == CRED_OK);
    CHECK_EQ_U64(test, g_one.filled.spans, 2);
    credfx_text(&g_built, CRED_SECRET, "MISSING");
    CHECK(test, credfx_fill(&g_one, credfx_str(&g_built), &store) == CRED_NO_SECRET);
    CHECK_EQ_U64(test, g_one.filled.spans, 0);
    CHECK(test, g_one.filled.span_start[0] == 0 && g_one.filled.span_bytes[0] == 0);
}

static void t_spans_count_from_the_start_of_the_value(ctest_t *test) {
    static credfx_secret secrets[NAMES];
    credfx_store store = {secrets, NAMES, "host.example"};
    cred_source source = credfx_source(&store);
    store_of(secrets, g_first);
    build_bearer();
    credfx_prepare(&g_one, sizeof g_one.storage, CRED_AUTHORIZATION_MAX);
    core_buf_put_str(&g_one.buf, credfx_view("Authorization: "));
    CHECK(test, cred_fill(credfx_str(&g_built), &source, &g_one.filled) == CRED_OK);
    CHECK(test, spans_are((const span_want[]){{0, 19}, {7, 12}}, 2));
    CHECK(test, memcmp(g_one.storage + 15 + 7, "Tok3nValueAb", 12) == 0);
}

CTEST_SUITE("cred_span", {"the_basic_value_and_its_base64_part_are_spans", t_the_basic_value_and_its_base64_part_are_spans},
            {"the_bearer_value_and_its_token_are_spans", t_the_bearer_value_and_its_token_are_spans},
            {"the_signature_is_one_span", t_the_signature_is_one_span},
            {"each_encoded_field_of_the_icash_body_is_a_span", t_each_encoded_field_of_the_icash_body_is_a_span},
            {"the_manage_token_in_its_body_is_one_span", t_the_manage_token_in_its_body_is_one_span},
            {"spans_stop_at_the_first_operation_that_is_not_a_group",
             t_spans_stop_at_the_first_operation_that_is_not_a_group},
            {"literals_alone_have_no_span", t_literals_alone_have_no_span},
            {"a_failed_fill_has_no_span", t_a_failed_fill_has_no_span},
            {"spans_count_from_the_start_of_the_value", t_spans_count_from_the_start_of_the_value})
