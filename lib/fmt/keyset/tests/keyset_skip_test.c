#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"


enum {
    MODULUS_ROOM = 520,
    KID_ROOM = 160,
    PEM_BYTES = 3072,
    MANY_JWKS = 300,
    STAT_MAX = 255,
    OVERLONG_CHARS = KEYSET_STRING_SCRATCH + 4,
    PEM_LINE = 65,
    TEXT_ROOM = 1024,
    EXPONENT_OF_FOUR_BYTES = 0x01000101
};

static const char rsa_e[] = "\"kty\":\"RSA\",\"e\":\"AQAB\"";

static keyset_store_t g_store;
static keyset_doc_stats_t g_stats;
static uint8_t g_modulus[MODULUS_ROOM];
static char g_text[TEXT_ROOM];
static char g_plain[TEXT_ROOM];

static keyset_doc_rc_t parse(core_str_t body) { return ksfx_parse(body, &g_store, &g_stats); }

static void expect_skipped(ctest_t *test, core_str_t body) {
    CHECK_EQ_I64(test, parse(body), KEYSET_E_NO_KEYS);
    CHECK_EQ_U64(test, g_stats.skipped, 1);
    CHECK_EQ_U64(test, g_stats.usable, 0);
}

static void expect_kept(ctest_t *test, core_str_t body) {
    CHECK_EQ_I64(test, parse(body), KEYSET_OK);
    CHECK_EQ_U64(test, g_stats.usable, 1);
    CHECK_EQ_U64(test, g_stats.skipped, 0);
}

static core_str_t two_keys_where_second_has(const char *rest) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_key(doc, "other", ksfx_modulus_2048_other(), rsa_e);
    ksfx_put(doc, ",");
    ksfx_put_key(doc, "this", ksfx_modulus_2048(), rest);
    ksfx_put(doc, "]}");
    return ksfx_text();
}

static void t_a_key_type_other_than_rsa_is_skipped(ctest_t *test) {
    core_str_t modulus = ksfx_modulus_2048();
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"EC\",\"e\":\"AQAB\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"rsa\",\"e\":\"AQAB\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA \",\"e\":\"AQAB\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"e\":\"AQAB\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":null,\"e\":\"AQAB\""));
}

static void t_an_algorithm_other_than_rs256_is_skipped(ctest_t *test) {
    core_str_t modulus = ksfx_modulus_2048();
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":\"RS384\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":\"PS256\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":\"rs256\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":\"none\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":[\"RS256\"]"));
}

static void t_a_use_other_than_sig_is_skipped(ctest_t *test) {
    core_str_t modulus = ksfx_modulus_2048();
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"use\":\"enc\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"use\":true"));
}

static core_str_t doc_with_kid_of(size_t len, char fill) {
    char kid[KID_ROOM];
    size_t modulus = len < sizeof kid ? len : sizeof kid - 1;
    memset(kid, fill, modulus);
    kid[modulus] = 0;
    return ksfx_one_key_doc(kid, ksfx_modulus_2048(), rsa_e);
}

static void t_a_kid_of_128_printable_bytes_is_kept_and_129_is_skipped(ctest_t *test) {
    expect_kept(test, doc_with_kid_of(KEYSET_KID_BYTES, '~'));
    CHECK_EQ_U64(test, g_store.key[0].kid_len, KEYSET_KID_BYTES);
    expect_skipped(test, doc_with_kid_of(KEYSET_KID_BYTES + 1, '!'));
}

static void t_a_kid_that_is_empty_or_not_printable_ascii_is_skipped(ctest_t *test) {
    core_str_t modulus = ksfx_modulus_2048();
    expect_skipped(test, ksfx_one_key_doc("5c1f 0e7a", modulus, rsa_e));
    expect_skipped(test, ksfx_one_key_doc("", modulus, rsa_e));
    expect_skipped(test, ksfx_one_key_doc("k\\u007f", modulus, rsa_e));
    expect_skipped(test, ksfx_one_key_doc("k\\u0000", modulus, rsa_e));
    expect_skipped(test, ksfx_one_key_doc("k\\t", modulus, rsa_e));
    expect_skipped(test, ksfx_one_key_doc("\xc3\xa9", modulus, rsa_e));
    expect_kept(test, ksfx_one_key_doc("!~", modulus, rsa_e));
}

static core_str_t doc_with_member_texts(const char *kid_value, core_str_t n_text) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[{\"kid\":");
    ksfx_put(doc, kid_value);
    ksfx_put(doc, ",\"kty\":\"RSA\",\"e\":\"AQAB\",\"n\":\"");
    core_buf_put_str(doc, n_text);
    ksfx_put(doc, "\"}]}");
    return ksfx_text();
}

static core_str_t modulus_text(char *room, size_t cap) {
    core_buf_t doc;
    if (!core_buf_init(&doc, room, cap)) {
        return (core_str_t){NULL, 0};
    }
    ksfx_put_b64(&doc, ksfx_modulus_2048());
    return core_buf_overflow(&doc) ? (core_str_t){NULL, 0} : core_buf_str(&doc);
}

static void t_a_kid_that_is_not_a_string_is_skipped(ctest_t *test) {
    core_str_t text = modulus_text(g_text, sizeof g_text);
    expect_kept(test, doc_with_member_texts("\"k\"", text));
    expect_skipped(test, doc_with_member_texts("7", text));
    expect_skipped(test, doc_with_member_texts("[\"k\"]", text));
    expect_skipped(test, doc_with_member_texts("{\"k\":\"k\"}", text));
    expect_skipped(test, doc_with_member_texts("null", text));
}

static core_str_t modulus_variant(core_str_t modulus, size_t lead_zeros, size_t drop_first, uint8_t last_xor) {
    size_t len = lead_zeros + modulus.len - drop_first;
    memset(g_modulus, 0, sizeof g_modulus);
    memcpy(g_modulus + lead_zeros, modulus.ptr + drop_first, modulus.len - drop_first);
    g_modulus[len - 1] ^= last_xor;
    return (core_str_t){(const char *)g_modulus, len};
}

static void t_a_modulus_rs256_refuses_is_skipped(ctest_t *test) {
    core_str_t modulus = ksfx_modulus_2048();
    expect_skipped(test, ksfx_one_key_doc("k", modulus_variant(modulus, 1, 0, 0), rsa_e));
    expect_skipped(test, ksfx_one_key_doc("k", modulus_variant(modulus, 0, 1, 0), rsa_e));
    expect_skipped(test, ksfx_one_key_doc("k", modulus_variant(modulus, 0, 0, 1), rsa_e));
    expect_kept(test, ksfx_one_key_doc("k", modulus_variant(modulus, 0, 0, 0), rsa_e));
}

static core_str_t doc_with_modulus_text_changed(size_t index, char byte, const char *tail) {
    core_str_t text = modulus_text(g_plain, sizeof g_plain);
    size_t len = text.len;
    memcpy(g_text, text.ptr, len);
    if (index < len) {
        g_text[index] = byte;
    }
    memcpy(g_text + len, tail, strlen(tail));
    return doc_with_member_texts("\"k\"", (core_str_t){g_text, len + strlen(tail)});
}

static void t_a_modulus_that_is_not_unpadded_base64url_is_skipped(ctest_t *test) {
    size_t last = ksfx_b64_len(ksfx_modulus_2048().len) - 1;
    expect_kept(test, doc_with_modulus_text_changed(SIZE_MAX, 0, ""));
    expect_skipped(test, doc_with_modulus_text_changed(0, '+', ""));
    expect_skipped(test, doc_with_modulus_text_changed(1, '/', ""));
    expect_skipped(test, doc_with_modulus_text_changed(2, ' ', ""));
    expect_skipped(test, doc_with_modulus_text_changed(SIZE_MAX, 0, "=="));
    expect_skipped(test, doc_with_modulus_text_changed(SIZE_MAX, 0, "AAA"));
    expect_skipped(test, doc_with_modulus_text_changed(last, 'B', ""));
}

static void t_a_modulus_longer_than_the_string_scratch_is_skipped(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[{\"kid\":\"k\",\"kty\":\"RSA\",\"e\":\"AQAB\",\"n\":\"");
    for (size_t index = 0; index < OVERLONG_CHARS; index++) {
        core_buf_put_char(doc, 'A');
    }
    ksfx_put(doc, "\"}]}");
    expect_skipped(test, ksfx_text());
}

static void t_an_exponent_rs256_refuses_is_skipped(ctest_t *test) {
    core_str_t modulus = ksfx_modulus_2048();
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQA\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AAEAAQ\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQABAQAB\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQ\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQAB=\""));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":65537"));
    expect_skipped(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\""));
    expect_kept(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"Aw\""));
    CHECK_EQ_U64(test, g_store.key[0].key.e, 3);
    expect_kept(test, ksfx_one_key_doc("k", modulus, "\"kty\":\"RSA\",\"e\":\"AQABAQ\""));
    CHECK_EQ_U64(test, g_store.key[0].key.e, EXPONENT_OF_FOUR_BYTES);
}

static void t_five_usable_keys_keep_four_and_drop_one(ctest_t *test) {
    static const char *const kids[] = {"k1", "k2", "k3", "k4", "k1"};
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    for (size_t index = 0; index < sizeof kids / sizeof kids[0]; index++) {
        ksfx_put(doc, index == 0 ? "" : ",");
        ksfx_put_rsa_key(doc, kids[index], index % 2 == 0 ? ksfx_modulus_2048() : ksfx_modulus_4096());
    }
    ksfx_put(doc, ",{\"kty\":\"EC\"}]}");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_OK);
    CHECK_EQ_U64(test, g_store.n_keys, KEYSET_KEYS_CAP);
    CHECK_EQ_MEM(test, g_store.key[3].kid, g_store.key[3].kid_len, "k4", 2);
    CHECK_EQ_U64(test, g_store.key[3].key.n_len, ksfx_modulus_4096().len);
    CHECK_EQ_U64(test, g_stats.usable, KEYSET_KEYS_CAP);
    CHECK_EQ_U64(test, g_stats.dropped, 1);
    CHECK_EQ_U64(test, g_stats.skipped, 1);
}

static void t_a_fifth_key_that_is_not_usable_is_skipped_not_dropped(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    for (int index = 0; index < KEYSET_KEYS_CAP; index++) {
        char kid[2] = {(char)('a' + index), 0};
        ksfx_put_rsa_key(doc, kid, ksfx_modulus_2048());
        ksfx_put(doc, ",");
    }
    ksfx_put_key(doc, "e", ksfx_modulus_2048(), "\"kty\":\"RSA\",\"e\":\"AQA\"");
    ksfx_put(doc, "]}");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_OK);
    CHECK_EQ_U64(test, g_stats.dropped, 0);
    CHECK_EQ_U64(test, g_stats.skipped, 1);
}

static void t_skipped_keys_are_counted_up_to_255(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    for (int index = 0; index < MANY_JWKS; index++) {
        ksfx_put(doc, index == 0 ? "{}" : ",{}");
    }
    ksfx_put(doc, "]}");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_E_NO_KEYS);
    CHECK_EQ_U64(test, g_stats.skipped, STAT_MAX);
}

static void put_pem_of(core_buf_t *doc, int bytes) {
    for (int index = 0; index < bytes; index++) {
        ksfx_put(doc, index % PEM_LINE == PEM_LINE - 1 ? "\\n" : "M");
    }
}

static void t_certificates_of_3_kb_are_validated_and_ignored(ctest_t *test) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"public_cert\":{\"kid\":\"k\",\"cert\":\"-----BEGIN CERTIFICATE-----\\n");
    put_pem_of(doc, PEM_BYTES);
    ksfx_put(doc, "\"},\"keys\":[");
    ksfx_put_key(doc, "k", ksfx_modulus_2048(), "\"kty\":\"RSA\",\"e\":\"AQAB\",\"x5c\":[\"");
    put_pem_of(doc, PEM_BYTES);
    ksfx_put(doc, "\"]}],\"public_certs\":[{\"cert\":\"");
    put_pem_of(doc, PEM_BYTES);
    ksfx_put(doc, "\xc3\"}]}");
    CHECK_EQ_I64(test, parse(ksfx_text()), KEYSET_E_JSON);
    core_buf_truncate(doc, core_buf_len(doc) - 5);
    ksfx_put(doc, "\"}]}");
    expect_kept(test, ksfx_text());
}

static void t_members_not_named_are_ignored_whatever_their_type(ctest_t *test) {
    const char *rest = "\"kty\":\"RSA\",\"e\":\"AQAB\",\"x\":{\"kid\":[1,{\"n\":2}]},\"y\":null";
    CHECK_EQ_I64(test, parse(two_keys_where_second_has(rest)), KEYSET_OK);
    CHECK_EQ_U64(test, g_stats.usable, 2);
    rest = "\"kty\":\"RSA\",\"e\":\"AQAB\",\"z\":-1.5e3,\"w\":false";
    expect_kept(test, ksfx_one_key_doc("k", ksfx_modulus_2048(), rest));
}

CTEST_SUITE("keyset_skip", {"a_key_type_other_than_rsa_is_skipped", t_a_key_type_other_than_rsa_is_skipped},
            {"an_algorithm_other_than_rs256_is_skipped", t_an_algorithm_other_than_rs256_is_skipped},
            {"a_use_other_than_sig_is_skipped", t_a_use_other_than_sig_is_skipped},
            {"a_kid_of_128_printable_bytes_is_kept_and_129_is_skipped",
             t_a_kid_of_128_printable_bytes_is_kept_and_129_is_skipped},
            {"a_kid_that_is_empty_or_not_printable_ascii_is_skipped",
             t_a_kid_that_is_empty_or_not_printable_ascii_is_skipped},
            {"a_kid_that_is_not_a_string_is_skipped", t_a_kid_that_is_not_a_string_is_skipped},
            {"a_modulus_rs256_refuses_is_skipped", t_a_modulus_rs256_refuses_is_skipped},
            {"a_modulus_that_is_not_unpadded_base64url_is_skipped",
             t_a_modulus_that_is_not_unpadded_base64url_is_skipped},
            {"a_modulus_longer_than_the_string_scratch_is_skipped",
             t_a_modulus_longer_than_the_string_scratch_is_skipped},
            {"an_exponent_rs256_refuses_is_skipped", t_an_exponent_rs256_refuses_is_skipped},
            {"five_usable_keys_keep_four_and_drop_one", t_five_usable_keys_keep_four_and_drop_one},
            {"a_fifth_key_that_is_not_usable_is_skipped_not_dropped",
             t_a_fifth_key_that_is_not_usable_is_skipped_not_dropped},
            {"skipped_keys_are_counted_up_to_255", t_skipped_keys_are_counted_up_to_255},
            {"certificates_of_3_kb_are_validated_and_ignored", t_certificates_of_3_kb_are_validated_and_ignored},
            {"members_not_named_are_ignored_whatever_their_type", t_members_not_named_are_ignored_whatever_their_type})
