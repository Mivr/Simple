#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keywire/keywire.h"

core_str_t kwfx_modulus_2048(void);
core_str_t kwfx_modulus_2048_other(void);
core_str_t kwfx_modulus_3072(void);
core_str_t kwfx_modulus_4096(void);
void kwfx_put_key(core_buf_t *b, const char *kid, core_str_t n, const char *rest);
void kwfx_put_rsa_key(core_buf_t *b, const char *kid, core_str_t n);
void kwfx_put(core_buf_t *b, const char *text);
core_buf_t *kwfx_doc(void);
core_str_t kwfx_text(void);
keywire_doc_rc_t kwfx_parse(core_str_t body, keywire_store_t *store, keywire_doc_stats_t *stats);
keywire_doc_rc_t kwfx_parse_text(const char *text, keywire_store_t *store, keywire_doc_stats_t *stats);
core_str_t kwfx_one_key_doc(const char *kid, core_str_t n, const char *rest);
core_str_t kwfx_example(void);

static const char rsa_e[] = "\"kty\":\"RSA\",\"e\":\"AQAB\"";

enum { EXPONENT_65537 = 65537, COPY_ROOM = 8192, REST_ROOM = 256 };

static keywire_store_t g_store;
static keywire_doc_stats_t g_stats;
static _Alignas(16) uint8_t g_scratch[KEYWIRE_SCRATCH_BYTES];
static char g_copy[COPY_ROOM];

static core_str_t example_copy(void) {
    core_str_t example = kwfx_example();
    size_t len = example.len < sizeof g_copy ? example.len : 0;
    memcpy(g_copy, example.ptr, len);
    return (core_str_t){g_copy, len};
}

static keywire_doc_rc_t parse(core_str_t body) { return kwfx_parse(body, &g_store, &g_stats); }

static keywire_doc_rc_t parse_text(const char *text) { return kwfx_parse_text(text, &g_store, &g_stats); }

static void expect_key(ctest_t *t, uint32_t at, const char *kid, core_str_t n) {
    const keywire_key_t *key = &g_store.key[at];
    CHECK_EQ_MEM(t, key->kid, key->kid_len, kid, strlen(kid));
    CHECK_EQ_U64(t, key->key.n_len, n.len);
    CHECK_EQ_U64(t, key->key.e, EXPONENT_65537);
    CHECK_EQ_MEM(t, key->key.n, key->key.n_len, n.ptr, n.len);
    CHECK(t, rs256_key_ok(&key->key));
}

static void expect_stats(ctest_t *t, uint8_t usable, uint8_t skipped, uint8_t dropped) {
    CHECK_EQ_U64(t, g_stats.usable, usable);
    CHECK_EQ_U64(t, g_stats.skipped, skipped);
    CHECK_EQ_U64(t, g_stats.dropped, dropped);
}

static void t_missing_outputs_and_short_scratch_are_argument_errors(ctest_t *t) {
    core_str_t body = kwfx_example();
    CHECK_EQ_I64(t, keywire_parse_doc(body, g_scratch, sizeof g_scratch, NULL, &g_stats), KEYWIRE_E_ARG);
    CHECK_EQ_I64(t, keywire_parse_doc(body, g_scratch, sizeof g_scratch, &g_store, NULL), KEYWIRE_E_ARG);
    CHECK_EQ_I64(t, keywire_parse_doc(body, NULL, sizeof g_scratch, &g_store, &g_stats), KEYWIRE_E_ARG);
    CHECK_EQ_I64(t, keywire_parse_doc(body, g_scratch, KEYWIRE_SCRATCH_BYTES - 1, &g_store, &g_stats), KEYWIRE_E_ARG);
    CHECK_EQ_I64(t, keywire_parse_doc((core_str_t){NULL, 1}, g_scratch, sizeof g_scratch, &g_store, &g_stats),
                 KEYWIRE_E_ARG);
    CHECK_EQ_I64(t, keywire_parse_doc(body, g_scratch, KEYWIRE_SCRATCH_BYTES, &g_store, &g_stats), KEYWIRE_OK);
}

static core_str_t example_padded_to(size_t len) {
    core_str_t example = example_copy();
    core_buf_t *b = kwfx_doc();
    core_buf_put(b, example.ptr, example.len);
    for (size_t at = example.len; at < len; at++) {
        core_buf_put_char(b, ' ');
    }
    return kwfx_text();
}

static void t_a_body_of_65536_bytes_is_read_and_one_more_is_too_large(ctest_t *t) {
    core_str_t body = example_padded_to(KEYWIRE_DOC_MAX);
    CHECK_EQ_U64(t, body.len, KEYWIRE_DOC_MAX);
    CHECK_EQ_I64(t, parse(body), KEYWIRE_OK);
    body = example_padded_to(KEYWIRE_DOC_MAX + 1);
    CHECK_EQ_U64(t, body.len, KEYWIRE_DOC_MAX + 1);
    CHECK_EQ_I64(t, parse(body), KEYWIRE_E_TOO_LARGE);
}

static void t_text_that_is_not_exactly_one_json_value_is_a_json_error(ctest_t *t) {
    CHECK_EQ_I64(t, parse((core_str_t){NULL, 0}), KEYWIRE_E_JSON);
    CHECK_EQ_I64(t, parse_text("   "), KEYWIRE_E_JSON);
    CHECK_EQ_I64(t, parse_text("{\"keys\":["), KEYWIRE_E_JSON);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[]} x"), KEYWIRE_E_JSON);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[]}{}"), KEYWIRE_E_JSON);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[],}"), KEYWIRE_E_JSON);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[{\"kid\":\"\xc3\x28\"}]}"), KEYWIRE_E_JSON);
    CHECK_EQ_I64(t, parse_text("\xef\xbb\xbf{\"keys\":[]}"), KEYWIRE_E_JSON);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[{\"n\":01}]}"), KEYWIRE_E_JSON);
}

static core_str_t example_with_depth(size_t depth) {
    core_str_t example = example_copy();
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"deep\":");
    for (size_t at = 1; at < depth; at++) {
        core_buf_put_char(b, '[');
    }
    for (size_t at = 1; at < depth; at++) {
        core_buf_put_char(b, ']');
    }
    core_buf_put_char(b, ',');
    core_buf_put(b, example.ptr + 1, example.len - 1);
    return kwfx_text();
}

static void t_nesting_of_depth_16_is_read_and_17_is_a_json_error(ctest_t *t) {
    CHECK_EQ_I64(t, parse(example_with_depth(KEYWIRE_DEPTH_MAX)), KEYWIRE_OK);
    CHECK_EQ_U64(t, g_store.n_keys, 2);
    CHECK_EQ_I64(t, parse(example_with_depth(KEYWIRE_DEPTH_MAX + 1)), KEYWIRE_E_JSON);
}

static void t_a_json_error_after_a_shape_error_is_a_json_error(ctest_t *t) {
    CHECK_EQ_I64(t, parse_text("[1,"), KEYWIRE_E_JSON);
    CHECK_EQ_I64(t, parse_text("{\"keys\":7,\"x\":}"), KEYWIRE_E_JSON);
}

static void t_a_value_that_is_not_an_object_is_a_shape_error(ctest_t *t) {
    CHECK_EQ_I64(t, parse_text("[{\"keys\":[]}]"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("\"keys\""), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("17"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("null"), KEYWIRE_E_SHAPE);
}

static void t_keys_missing_or_twice_at_the_top_is_a_shape_error(ctest_t *t) {
    CHECK_EQ_I64(t, parse_text("{}"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("{\"public_cert\":{\"keys\":[]}}"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("{\"Keys\":[]}"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[],\"keys\":[]}"), KEYWIRE_E_SHAPE);
}

static void t_keys_that_is_not_an_array_is_a_shape_error(ctest_t *t) {
    CHECK_EQ_I64(t, parse_text("{\"keys\":{}}"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("{\"keys\":\"[]\"}"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("{\"keys\":null}"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("{\"keys\":0}"), KEYWIRE_E_SHAPE);
}

static void t_an_element_of_keys_that_is_not_an_object_is_a_shape_error(ctest_t *t) {
    CHECK_EQ_I64(t, parse_text("{\"keys\":[\"k\"]}"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[[]]}"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[{},1]}"), KEYWIRE_E_SHAPE);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[null]}"), KEYWIRE_E_SHAPE);
}

static void expect_member_twice_is_shape(ctest_t *t, const char *member) {
    char rest[REST_ROOM];
    core_buf_t b;
    CHECK(t, core_buf_init(&b, rest, sizeof rest));
    core_buf_put_str(&b, core_str_from_cstr("\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"e\":\"AQAB\","));
    core_buf_put_str(&b, core_str_from_cstr(member));
    CHECK(t, !core_buf_overflow(&b));
    CHECK_EQ_I64(t, parse(kwfx_one_key_doc("5c1f0e7a", kwfx_modulus_2048(), core_buf_cstr(&b))), KEYWIRE_E_SHAPE);
}

static void t_a_jwk_with_a_named_member_twice_is_a_shape_error(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_key(b, "5c1f0e7a", kwfx_modulus_2048(), "\"kty\":\"RSA\",\"e\":\"AQAB\",\"x\":1,\"x\":2");
    kwfx_put(b, "]}");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_OK);
    expect_member_twice_is_shape(t, "\"kid\":\"9d22a6b1\"");
    expect_member_twice_is_shape(t, "\"kty\":\"RSA\"");
    expect_member_twice_is_shape(t, "\"alg\":\"RS256\"");
    expect_member_twice_is_shape(t, "\"use\":\"sig\"");
    expect_member_twice_is_shape(t, "\"n\":7");
    expect_member_twice_is_shape(t, "\"e\":{}");
}

static void t_a_shape_error_wins_over_a_duplicate_kid(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_rsa_key(b, "5c1f0e7a", kwfx_modulus_2048());
    kwfx_put(b, ",");
    kwfx_put_rsa_key(b, "5c1f0e7a", kwfx_modulus_2048_other());
    kwfx_put(b, "],\"keys\":[]}");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_E_SHAPE);
}

static void t_two_usable_keys_with_the_same_kid_are_refused(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_rsa_key(b, "5c1f0e7a", kwfx_modulus_2048());
    kwfx_put(b, ",");
    kwfx_put_rsa_key(b, "5c1f0e7a", kwfx_modulus_2048_other());
    kwfx_put(b, "]}");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_E_DUPLICATE_KID);
}

static void t_a_skipped_key_does_not_count_as_a_duplicate(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_rsa_key(b, "5c1f0e7a", kwfx_modulus_2048());
    kwfx_put(b, ",");
    kwfx_put_key(b, "5c1f0e7a", kwfx_modulus_2048_other(), "\"kty\":\"EC\",\"e\":\"AQAB\"");
    kwfx_put(b, "]}");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_OK);
    expect_stats(t, 1, 1, 0);
}

static void t_a_document_without_a_usable_key_has_no_keys(ctest_t *t) {
    CHECK_EQ_I64(t, parse_text("{\"keys\":[]}"), KEYWIRE_E_NO_KEYS);
    CHECK_EQ_I64(t, parse_text("{\"keys\":[{},{\"kty\":\"RSA\"}]}"), KEYWIRE_E_NO_KEYS);
    expect_stats(t, 0, 2, 0);
}

static void t_the_example_gives_two_keys_in_document_order(ctest_t *t) {
    memset(&g_store, 0xA5, sizeof g_store);
    CHECK_EQ_I64(t, parse(kwfx_example()), KEYWIRE_OK);
    CHECK_EQ_U64(t, g_store.n_keys, 2);
    CHECK_EQ_I64(t, g_store.fetched_utc, 0);
    expect_key(t, 0, "5c1f0e7a", kwfx_modulus_2048());
    expect_key(t, 1, "9d22a6b1", kwfx_modulus_2048_other());
    expect_stats(t, 2, 0, 0);
    CHECK_EQ_U64(t, g_store.key[2].kid_len, 0);
    CHECK_EQ_U64(t, g_store.key[3].key.n_len, 0);
}

static void t_keys_of_3072_and_4096_bits_are_usable(ctest_t *t) {
    CHECK_EQ_I64(t, parse(kwfx_one_key_doc("k4096", kwfx_modulus_4096(), rsa_e)), KEYWIRE_OK);
    expect_key(t, 0, "k4096", kwfx_modulus_4096());
    CHECK_EQ_I64(t, parse(kwfx_one_key_doc("k3072", kwfx_modulus_3072(), rsa_e)), KEYWIRE_OK);
    expect_key(t, 0, "k3072", kwfx_modulus_3072());
}

static void t_alg_and_use_may_be_absent(ctest_t *t) {
    core_str_t n = kwfx_modulus_2048();
    CHECK_EQ_I64(t, parse(kwfx_one_key_doc("a", n, "\"e\":\"AQAB\",\"kty\":\"RSA\"")), KEYWIRE_OK);
    expect_key(t, 0, "a", n);
    CHECK_EQ_I64(t, parse(kwfx_one_key_doc("b", n, "\"e\":\"AQAB\",\"kty\":\"RSA\",\"alg\":\"RS256\"")), KEYWIRE_OK);
    CHECK_EQ_I64(t, parse(kwfx_one_key_doc("c", n, "\"e\":\"AQAB\",\"kty\":\"RSA\",\"use\":\"sig\"")), KEYWIRE_OK);
    expect_stats(t, 1, 0, 0);
}

static void t_whitespace_and_member_order_do_not_matter(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, " \r\n\t{ \"public_certs\" : [ ] , \"keys\" : [ ");
    kwfx_put_key(b, "z", kwfx_modulus_2048(), "\"e\" : \"AQAB\" , \"use\":\"sig\",\"alg\":\"RS256\",\"kty\":\"RSA\"");
    kwfx_put(b, " ] , \"tail\" : { \"keys\" : 1 } } \n");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_OK);
    expect_key(t, 0, "z", kwfx_modulus_2048());
}

static void t_escaped_member_names_and_values_are_decoded(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"k\\u0065ys\":[");
    kwfx_put_key(b, "k\\/1", kwfx_modulus_2048(), "\"kt\\u0079\":\"\\u0052SA\",\"e\":\"AQAB\"");
    kwfx_put(b, "]}");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_OK);
    expect_key(t, 0, "k/1", kwfx_modulus_2048());
}

CTEST_SUITE("keywire_doc", {"missing_outputs_and_short_scratch_are_argument_errors",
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
