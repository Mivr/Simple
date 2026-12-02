#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { NAME_ROOM = 80 };

static credfx_template g_built;
static char g_long_text[CRED_OUT_MAX + 2];

static cred_rc checked(void) {
    return cred_check(credfx_str(&g_built));
}

static cred_rc one_leaf(uint8_t kind, const char *text) {
    credfx_clear(&g_built);
    credfx_text(&g_built, kind, text);
    return checked();
}

static void t_an_empty_template_is_ok(ctest_t *test) {
    core_str_t none = {NULL, 0};
    CHECK(test, cred_check(none) == CRED_OK);
    credfx_clear(&g_built);
    CHECK(test, checked() == CRED_OK);
}

static void t_a_run_of_leaves_is_ok(ctest_t *test) {
    CHECK(test, one_leaf(CRED_LITERAL, "plain") == CRED_OK);
    credfx_text(&g_built, CRED_SECRET, "NAME_1");
    credfx_text(&g_built, CRED_TAKEN, "access.token-2");
    credfx_text(&g_built, CRED_LITERAL, "");
    CHECK(test, checked() == CRED_OK);
}

static void t_a_null_pointer_with_bytes_is_malformed(ctest_t *test) {
    core_str_t broken = {NULL, 4};
    CHECK(test, cred_check(broken) == CRED_MALFORMED);
}

static void t_a_truncated_header_or_payload_is_malformed(ctest_t *test) {
    for (size_t cut = 1; cut < 4; cut++) {
        credfx_clear(&g_built);
        credfx_text(&g_built, CRED_LITERAL, "abc");
        g_built.len = cut;
        CHECK(test, checked() == CRED_MALFORMED);
    }
    credfx_clear(&g_built);
    credfx_text(&g_built, CRED_SECRET, "abc");
    g_built.len--;
    CHECK(test, checked() == CRED_MALFORMED);
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_LITERAL, 0, 0xFFFF);
    CHECK(test, checked() == CRED_MALFORMED);
}

static void t_an_unknown_kind_is_malformed(ctest_t *test) {
    static const uint8_t kinds[] = {0, CRED_PERCENT + 1, 0x80, 0xFF};
    for (size_t index = 0; index < sizeof kinds; index++) {
        credfx_clear(&g_built);
        credfx_op(&g_built, kinds[index], 0, 0);
        CHECK(test, checked() == CRED_MALFORMED);
        credfx_clear(&g_built);
        credfx_op(&g_built, kinds[index], 1, 0);
        credfx_text(&g_built, CRED_LITERAL, "x");
        CHECK(test, checked() == CRED_MALFORMED);
    }
}

static void t_a_leaf_with_operands_is_malformed(ctest_t *test) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_LITERAL, 1, 1);
    credfx_text(&g_built, CRED_LITERAL, "");
    CHECK(test, checked() == CRED_MALFORMED);
}

static void t_names_must_be_1_to_64_letters_digits_dot_dash_or_underscore(ctest_t *test) {
    static const char *const bad[] = {"", "with space", "quote\"", "back\\slash", "colon:", "caf\xc3\xa9", "nul\x01"};
    char name[NAME_ROOM];
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, one_leaf(CRED_SECRET, bad[index]) == CRED_MALFORMED);
        CHECK(test, one_leaf(CRED_TAKEN, bad[index]) == CRED_MALFORMED);
    }
    memset(name, 'N', sizeof name);
    name[CRED_RULE_NAME_MAX] = '\0';
    CHECK(test, one_leaf(CRED_SECRET, name) == CRED_OK);
    name[CRED_RULE_NAME_MAX] = 'N';
    name[CRED_RULE_NAME_MAX + 1] = '\0';
    CHECK(test, one_leaf(CRED_SECRET, name) == CRED_MALFORMED);
}

static void t_a_literal_above_4096_bytes_is_too_long(ctest_t *test) {
    memset(g_long_text, 'L', sizeof g_long_text);
    g_long_text[CRED_OUT_MAX] = '\0';
    CHECK(test, one_leaf(CRED_LITERAL, g_long_text) == CRED_OK);
    g_long_text[CRED_OUT_MAX] = 'L';
    g_long_text[CRED_OUT_MAX + 1] = '\0';
    CHECK(test, one_leaf(CRED_LITERAL, g_long_text) == CRED_TOO_LONG);
}

static cred_rc operation_over_literals(uint8_t kind, uint8_t operands, uint16_t bytes) {
    credfx_clear(&g_built);
    credfx_op(&g_built, kind, operands, bytes);
    for (uint8_t count = 0; count < operands; count++) {
        credfx_text(&g_built, CRED_LITERAL, "ab");
    }
    return checked();
}

static void t_unary_operations_take_one_operand_and_no_bytes(ctest_t *test) {
    static const uint8_t unary[] = {CRED_BASE64,     CRED_BASE64URL,   CRED_HEX_DECODE,
                                    CRED_HEX_UPPER,  CRED_JSON_STRING, CRED_PERCENT};
    for (size_t index = 0; index < sizeof unary; index++) {
        CHECK(test, operation_over_literals(unary[index], 1, 0) == CRED_OK);
        CHECK(test, operation_over_literals(unary[index], 0, 0) == CRED_MALFORMED);
        CHECK(test, operation_over_literals(unary[index], 2, 0) == CRED_MALFORMED);
        CHECK(test, operation_over_literals(unary[index], 1, 1) == CRED_MALFORMED);
    }
}

static void t_hmac_takes_two_operands_and_a_group_one_or_more(ctest_t *test) {
    CHECK(test, operation_over_literals(CRED_HMAC_SHA256, 2, 0) == CRED_OK);
    CHECK(test, operation_over_literals(CRED_HMAC_SHA256, 1, 0) == CRED_MALFORMED);
    CHECK(test, operation_over_literals(CRED_HMAC_SHA256, 3, 0) == CRED_MALFORMED);
    CHECK(test, operation_over_literals(CRED_GROUP, 1, 0) == CRED_OK);
    CHECK(test, operation_over_literals(CRED_GROUP, 31, 0) == CRED_OK);
    CHECK(test, operation_over_literals(CRED_GROUP, 0, 0) == CRED_MALFORMED);
    CHECK(test, operation_over_literals(CRED_GROUP, 2, 7) == CRED_MALFORMED);
}

static void t_truncate_takes_1_to_4096_bytes(ctest_t *test) {
    CHECK(test, operation_over_literals(CRED_TRUNCATE, 1, 1) == CRED_OK);
    CHECK(test, operation_over_literals(CRED_TRUNCATE, 1, CRED_OUT_MAX) == CRED_OK);
    CHECK(test, operation_over_literals(CRED_TRUNCATE, 1, 0) == CRED_MALFORMED);
    CHECK(test, operation_over_literals(CRED_TRUNCATE, 1, CRED_OUT_MAX + 1) == CRED_MALFORMED);
    CHECK(test, operation_over_literals(CRED_TRUNCATE, 2, 4) == CRED_MALFORMED);
}

static void t_an_operation_without_its_operands_is_malformed(ctest_t *test) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, 3, 0);
    credfx_text(&g_built, CRED_LITERAL, "a");
    credfx_text(&g_built, CRED_LITERAL, "b");
    CHECK(test, checked() == CRED_MALFORMED);
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_HMAC_SHA256, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, "key");
    CHECK(test, checked() == CRED_MALFORMED);
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_BASE64, 1, 0);
    CHECK(test, checked() == CRED_MALFORMED);
}

static void t_32_segments_are_allowed_and_33_are_malformed(ctest_t *test) {
    credfx_clear(&g_built);
    for (int count = 0; count < CRED_SEGMENTS; count++) {
        credfx_text(&g_built, CRED_LITERAL, "s");
    }
    CHECK(test, checked() == CRED_OK);
    credfx_text(&g_built, CRED_LITERAL, "s");
    CHECK(test, checked() == CRED_MALFORMED);
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, CRED_SEGMENTS, 0);
    for (int count = 0; count < CRED_SEGMENTS; count++) {
        credfx_text(&g_built, CRED_LITERAL, "s");
    }
    CHECK(test, checked() == CRED_MALFORMED);
}

static cred_rc nested_groups(int levels) {
    credfx_clear(&g_built);
    for (int level = 0; level < levels; level++) {
        credfx_op(&g_built, CRED_GROUP, 1, 0);
    }
    credfx_text(&g_built, CRED_LITERAL, "deep");
    return checked();
}

static void t_an_operation_inside_4_others_is_allowed_and_inside_5_malformed(ctest_t *test) {
    CHECK(test, nested_groups(CRED_DEPTH + 1) == CRED_OK);
    CHECK(test, nested_groups(CRED_DEPTH + 2) == CRED_MALFORMED);
    CHECK(test, nested_groups(1) == CRED_OK);
}

CTEST_SUITE("cred_check", {"an_empty_template_is_ok", t_an_empty_template_is_ok},
            {"a_run_of_leaves_is_ok", t_a_run_of_leaves_is_ok},
            {"a_null_pointer_with_bytes_is_malformed", t_a_null_pointer_with_bytes_is_malformed},
            {"a_truncated_header_or_payload_is_malformed", t_a_truncated_header_or_payload_is_malformed},
            {"an_unknown_kind_is_malformed", t_an_unknown_kind_is_malformed},
            {"a_leaf_with_operands_is_malformed", t_a_leaf_with_operands_is_malformed},
            {"names_must_be_1_to_64_letters_digits_dot_dash_or_underscore",
             t_names_must_be_1_to_64_letters_digits_dot_dash_or_underscore},
            {"a_literal_above_4096_bytes_is_too_long", t_a_literal_above_4096_bytes_is_too_long},
            {"unary_operations_take_one_operand_and_no_bytes", t_unary_operations_take_one_operand_and_no_bytes},
            {"hmac_takes_two_operands_and_a_group_one_or_more", t_hmac_takes_two_operands_and_a_group_one_or_more},
            {"truncate_takes_1_to_4096_bytes", t_truncate_takes_1_to_4096_bytes},
            {"an_operation_without_its_operands_is_malformed", t_an_operation_without_its_operands_is_malformed},
            {"32_segments_are_allowed_and_33_are_malformed", t_32_segments_are_allowed_and_33_are_malformed},
            {"an_operation_inside_4_others_is_allowed_and_inside_5_malformed",
             t_an_operation_inside_4_others_is_allowed_and_inside_5_malformed})
