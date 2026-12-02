#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"


static const char rsa_e[] = "\"kty\":\"RSA\",\"e\":\"AQAB\"";

enum { EXPONENT_65537 = 65537, COPY_ROOM = 8192, REST_ROOM = 256 };

static keyset_store_t g_store;
static keyset_doc_stats_t g_stats;
static _Alignas(16) uint8_t g_scratch[KEYSET_SCRATCH_BYTES];
static char g_copy[COPY_ROOM];

static core_str_t example_copy(void) {
    core_str_t example = ksfx_example();
    size_t len = example.len < sizeof g_copy ? example.len : 0;
    memcpy(g_copy, example.ptr, len);
    return (core_str_t){g_copy, len};
}

static keyset_doc_rc_t parse(core_str_t body) { return ksfx_parse(body, &g_store, &g_stats); }

static keyset_doc_rc_t parse_text(const char *text) { return ksfx_parse_text(text, &g_store, &g_stats); }

static void expect_key(ctest_t *test, uint32_t index, const char *kid, core_str_t modulus) {
    const keyset_key_t *key = &g_store.key[index];
    CHECK_EQ_MEM(test, key->kid, key->kid_len, kid, strlen(kid));
    CHECK_EQ_U64(test, key->key.n_len, modulus.len);
    CHECK_EQ_U64(test, key->key.e, EXPONENT_65537);
    CHECK_EQ_MEM(test, key->key.n, key->key.n_len, modulus.ptr, modulus.len);
    CHECK(test, rs256_key_ok(&key->key));
}

static void expect_stats(ctest_t *test, uint8_t usable, uint8_t skipped, uint8_t dropped) {
    CHECK_EQ_U64(test, g_stats.usable, usable);
    CHECK_EQ_U64(test, g_stats.skipped, skipped);
    CHECK_EQ_U64(test, g_stats.dropped, dropped);
}

static keyset_scratch_t scratch_of(void *bytes, size_t cap) { return (keyset_scratch_t){bytes, cap}; }

static void t_missing_outputs_and_short_scratch_are_argument_errors(ctest_t *test) {
    core_str_t body = ksfx_example();
    keyset_scratch_t whole = scratch_of(g_scratch, sizeof g_scratch);
    CHECK_EQ_I64(test, keyset_parse_doc(body, whole, NULL, &g_stats), KEYSET_E_ARG);
    CHECK_EQ_I64(test, keyset_parse_doc(body, whole, &g_store, NULL), KEYSET_E_ARG);
    CHECK_EQ_I64(test, keyset_parse_doc(body, scratch_of(NULL, sizeof g_scratch), &g_store, &g_stats), KEYSET_E_ARG);
    CHECK_EQ_I64(test, keyset_parse_doc(body, scratch_of(g_scratch, KEYSET_SCRATCH_BYTES - 1), &g_store, &g_stats),
                 KEYSET_E_ARG);
    CHECK_EQ_I64(test, keyset_parse_doc((core_str_t){NULL, 1}, whole, &g_store, &g_stats), KEYSET_E_ARG);
    CHECK_EQ_I64(test, keyset_parse_doc(body, scratch_of(g_scratch, KEYSET_SCRATCH_BYTES), &g_store, &g_stats),
                 KEYSET_OK);
}

static core_str_t example_padded_to(size_t len) {
    core_str_t example = example_copy();
    core_buf_t *doc = ksfx_doc();
    core_buf_put(doc, example.ptr, example.len);
    for (size_t index = example.len; index < len; index++) {
        core_buf_put_char(doc, ' ');
    }
    return ksfx_text();
}

static void t_a_body_of_65536_bytes_is_read_and_one_more_is_too_large(ctest_t *test) {
    core_str_t body = example_padded_to(KEYSET_DOC_MAX);
    CHECK_EQ_U64(test, body.len, KEYSET_DOC_MAX);
    CHECK_EQ_I64(test, parse(body), KEYSET_OK);
    body = example_padded_to(KEYSET_DOC_MAX + 1);
    CHECK_EQ_U64(test, body.len, KEYSET_DOC_MAX + 1);
    CHECK_EQ_I64(test, parse(body), KEYSET_E_TOO_LARGE);
}

static void t_text_that_is_not_exactly_one_json_value_is_a_json_error(ctest_t *test) {
    CHECK_EQ_I64(test, parse((core_str_t){NULL, 0}), KEYSET_E_JSON);
    CHECK_EQ_I64(test, parse_text("   "), KEYSET_E_JSON);
    CHECK_EQ_I64(test, parse_text("{\"keys\":["), KEYSET_E_JSON);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[]} x"), KEYSET_E_JSON);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[]}{}"), KEYSET_E_JSON);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[],}"), KEYSET_E_JSON);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[{\"kid\":\"\xc3\x28\"}]}"), KEYSET_E_JSON);
    CHECK_EQ_I64(test, parse_text("\xef\xbb\xbf{\"keys\":[]}"), KEYSET_E_JSON);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[{\"n\":01}]}"), KEYSET_E_JSON);
}

static core_str_t example_with_depth(size_t depth) {
    core_str_t example = example_copy();
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"deep\":");
    for (size_t index = 1; index < depth; index++) {
        core_buf_put_char(doc, '[');
    }
    for (size_t index = 1; index < depth; index++) {
        core_buf_put_char(doc, ']');
    }
    core_buf_put_char(doc, ',');
    core_buf_put(doc, example.ptr + 1, example.len - 1);
    return ksfx_text();
}

static void t_nesting_of_depth_16_is_read_and_17_is_a_json_error(ctest_t *test) {
    CHECK_EQ_I64(test, parse(example_with_depth(KEYSET_DEPTH_MAX)), KEYSET_OK);
    CHECK_EQ_U64(test, g_store.n_keys, 2);
    CHECK_EQ_I64(test, parse(example_with_depth(KEYSET_DEPTH_MAX + 1)), KEYSET_E_JSON);
}

static void t_a_json_error_after_a_shape_error_is_a_json_error(ctest_t *test) {
    CHECK_EQ_I64(test, parse_text("[1,"), KEYSET_E_JSON);
    CHECK_EQ_I64(test, parse_text("{\"keys\":7,\"x\":}"), KEYSET_E_JSON);
}

static void t_a_value_that_is_not_an_object_is_a_shape_error(ctest_t *test) {
    CHECK_EQ_I64(test, parse_text("[{\"keys\":[]}]"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("\"keys\""), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("17"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("null"), KEYSET_E_SHAPE);
}

static void t_keys_missing_or_twice_at_the_top_is_a_shape_error(ctest_t *test) {
    CHECK_EQ_I64(test, parse_text("{}"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("{\"public_cert\":{\"keys\":[]}}"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("{\"Keys\":[]}"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[],\"keys\":[]}"), KEYSET_E_SHAPE);
}

static void t_keys_that_is_not_an_array_is_a_shape_error(ctest_t *test) {
    CHECK_EQ_I64(test, parse_text("{\"keys\":{}}"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("{\"keys\":\"[]\"}"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("{\"keys\":null}"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("{\"keys\":0}"), KEYSET_E_SHAPE);
}

static void t_an_element_of_keys_that_is_not_an_object_is_a_shape_error(ctest_t *test) {
    CHECK_EQ_I64(test, parse_text("{\"keys\":[\"k\"]}"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[[]]}"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[{},1]}"), KEYSET_E_SHAPE);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[null]}"), KEYSET_E_SHAPE);
}

static void expect_member_twice_is_shape(ctest_t *test, const char *member) {
    char rest[REST_ROOM];
    core_buf_t doc;
    CHECK(test, core_buf_init(&doc, rest, sizeof rest));
    core_buf_put_str(&doc, core_str_from_cstr("\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"e\":\"AQAB\","));
    core_buf_put_str(&doc, core_str_from_cstr(member));
    CHECK(test, !core_buf_overflow(&doc));
    CHECK_EQ_I64(test, parse(ksfx_one_key_doc("5c1f0e7a", ksfx_modulus_2048(), core_buf_cstr(&doc))), KEYSET_E_SHAPE);
}

static void t_a_jwk_with_a_named_member_twice_is_a_shape_error(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_key(doc, "5c1f0e7a", ksfx_modulus_2048(), "\"kty\":\"RSA\",\"e\":\"AQAB\",\"x\":1,\"x\":2");
    ksfx_put(doc, "]}");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_OK);
    expect_member_twice_is_shape(test, "\"kid\":\"9d22a6b1\"");
    expect_member_twice_is_shape(test, "\"kty\":\"RSA\"");
    expect_member_twice_is_shape(test, "\"alg\":\"RS256\"");
    expect_member_twice_is_shape(test, "\"use\":\"sig\"");
    expect_member_twice_is_shape(test, "\"n\":7");
    expect_member_twice_is_shape(test, "\"e\":{}");
}

static void t_a_shape_error_wins_over_a_duplicate_kid(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_rsa_key(doc, "5c1f0e7a", ksfx_modulus_2048());
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "5c1f0e7a", ksfx_modulus_2048_other());
    ksfx_put(doc, "],\"keys\":[]}");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_E_SHAPE);
}

static void t_two_usable_keys_with_the_same_kid_are_refused(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_rsa_key(doc, "5c1f0e7a", ksfx_modulus_2048());
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "5c1f0e7a", ksfx_modulus_2048_other());
    ksfx_put(doc, "]}");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_E_DUPLICATE_KID);
}

static void t_a_skipped_key_does_not_count_as_a_duplicate(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_rsa_key(doc, "5c1f0e7a", ksfx_modulus_2048());
    ksfx_put(doc, ",");
    ksfx_put_key(doc, "5c1f0e7a", ksfx_modulus_2048_other(), "\"kty\":\"EC\",\"e\":\"AQAB\"");
    ksfx_put(doc, "]}");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_OK);
    expect_stats(test, 1, 1, 0);
}

static void t_a_document_without_a_usable_key_has_no_keys(ctest_t *test) {
    CHECK_EQ_I64(test, parse_text("{\"keys\":[]}"), KEYSET_E_NO_KEYS);
    CHECK_EQ_I64(test, parse_text("{\"keys\":[{},{\"kty\":\"RSA\"}]}"), KEYSET_E_NO_KEYS);
    expect_stats(test, 0, 2, 0);
}

static void t_the_example_gives_two_keys_in_document_order(ctest_t *test) {
    memset(&g_store, 0xA5, sizeof g_store);
    CHECK_EQ_I64(test, parse(ksfx_example()), KEYSET_OK);
    CHECK_EQ_U64(test, g_store.n_keys, 2);
    CHECK_EQ_I64(test, g_store.fetched_utc, 0);
    expect_key(test, 0, "5c1f0e7a", ksfx_modulus_2048());
    expect_key(test, 1, "9d22a6b1", ksfx_modulus_2048_other());
    expect_stats(test, 2, 0, 0);
    CHECK_EQ_U64(test, g_store.key[2].kid_len, 0);
    CHECK_EQ_U64(test, g_store.key[3].key.n_len, 0);
}

static void t_keys_of_3072_and_4096_bits_are_usable(ctest_t *test) {
    CHECK_EQ_I64(test, parse(ksfx_one_key_doc("k4096", ksfx_modulus_4096(), rsa_e)), KEYSET_OK);
    expect_key(test, 0, "k4096", ksfx_modulus_4096());
    CHECK_EQ_I64(test, parse(ksfx_one_key_doc("k3072", ksfx_modulus_3072(), rsa_e)), KEYSET_OK);
    expect_key(test, 0, "k3072", ksfx_modulus_3072());
}

static void t_alg_and_use_may_be_absent(ctest_t *test) {
    core_str_t modulus = ksfx_modulus_2048();
    CHECK_EQ_I64(test, parse(ksfx_one_key_doc("a", modulus, "\"e\":\"AQAB\",\"kty\":\"RSA\"")), KEYSET_OK);
    expect_key(test, 0, "a", modulus);
    CHECK_EQ_I64(test, parse(ksfx_one_key_doc("b", modulus, "\"e\":\"AQAB\",\"kty\":\"RSA\",\"alg\":\"RS256\"")), KEYSET_OK);
    CHECK_EQ_I64(test, parse(ksfx_one_key_doc("c", modulus, "\"e\":\"AQAB\",\"kty\":\"RSA\",\"use\":\"sig\"")), KEYSET_OK);
    expect_stats(test, 1, 0, 0);
}

static void t_whitespace_and_member_order_do_not_matter(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, " \r\n\t{ \"public_certs\" : [ ] , \"keys\" : [ ");
    ksfx_put_key(doc, "z", ksfx_modulus_2048(), "\"e\" : \"AQAB\" , \"use\":\"sig\",\"alg\":\"RS256\",\"kty\":\"RSA\"");
    ksfx_put(doc, " ] , \"tail\" : { \"keys\" : 1 } } \n");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_OK);
    expect_key(test, 0, "z", ksfx_modulus_2048());
}

static void t_escaped_member_names_and_values_are_decoded(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"k\\u0065ys\":[");
    ksfx_put_key(doc, "k\\/1", ksfx_modulus_2048(), "\"kt\\u0079\":\"\\u0052SA\",\"e\":\"AQAB\"");
    ksfx_put(doc, "]}");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_OK);
    expect_key(test, 0, "k/1", ksfx_modulus_2048());
}

CTEST_SUITE("keyset_doc", {"missing_outputs_and_short_scratch_are_argument_errors",
                             t_missing_outputs_and_short_scratch_are_argument_errors},
            {"a_body_of_65536_bytes_is_read_and_one_more_is_too_large",
             t_a_body_of_65536_bytes_is_read_and_one_more_is_too_large},
            {"text_that_is_not_exactly_one_json_value_is_a_json_error",
             t_text_that_is_not_exactly_one_json_value_is_a_json_error},
            {"nesting_of_depth_16_is_read_and_17_is_a_json_error",
             t_nesting_of_depth_16_is_read_and_17_is_a_json_error},
            {"a_json_error_after_a_shape_error_is_a_json_error", t_a_json_error_after_a_shape_error_is_a_json_error},
            {"a_value_that_is_not_an_object_is_a_shape_error", t_a_value_that_is_not_an_object_is_a_shape_error},
            {"keys_missing_or_twice_at_the_top_is_a_shape_error", t_keys_missing_or_twice_at_the_top_is_a_shape_error},
            {"keys_that_is_not_an_array_is_a_shape_error", t_keys_that_is_not_an_array_is_a_shape_error},
            {"an_element_of_keys_that_is_not_an_object_is_a_shape_error",
             t_an_element_of_keys_that_is_not_an_object_is_a_shape_error},
            {"a_jwk_with_a_named_member_twice_is_a_shape_error", t_a_jwk_with_a_named_member_twice_is_a_shape_error},
            {"a_shape_error_wins_over_a_duplicate_kid", t_a_shape_error_wins_over_a_duplicate_kid},
            {"two_usable_keys_with_the_same_kid_are_refused", t_two_usable_keys_with_the_same_kid_are_refused},
            {"a_skipped_key_does_not_count_as_a_duplicate", t_a_skipped_key_does_not_count_as_a_duplicate},
            {"a_document_without_a_usable_key_has_no_keys", t_a_document_without_a_usable_key_has_no_keys},
            {"the_example_gives_two_keys_in_document_order", t_the_example_gives_two_keys_in_document_order},
            {"keys_of_3072_and_4096_bits_are_usable", t_keys_of_3072_and_4096_bits_are_usable},
            {"alg_and_use_may_be_absent", t_alg_and_use_may_be_absent},
            {"whitespace_and_member_order_do_not_matter", t_whitespace_and_member_order_do_not_matter},
            {"escaped_member_names_and_values_are_decoded", t_escaped_member_names_and_values_are_decoded})
