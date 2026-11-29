#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keywire/keywire.h"

core_str_t kwfx_modulus_2048(void);
core_str_t kwfx_modulus_2048_other(void);
core_str_t kwfx_modulus_4096(void);
void kwfx_put_b64(core_buf_t *b, core_str_t raw);
size_t kwfx_b64_len(size_t raw_len);
void kwfx_put_key(core_buf_t *b, const char *kid, core_str_t n, const char *rest);
void kwfx_put_rsa_key(core_buf_t *b, const char *kid, core_str_t n);
void kwfx_put(core_buf_t *b, const char *text);
core_buf_t *kwfx_doc(void);
core_str_t kwfx_text(void);
keywire_doc_rc_t kwfx_parse(core_str_t body, keywire_store_t *store, keywire_doc_stats_t *stats);
core_str_t kwfx_one_key_doc(const char *kid, core_str_t n, const char *rest);

enum {
    MODULUS_ROOM = 520,
    KID_ROOM = 160,
    PEM_BYTES = 3072,
    MANY_JWKS = 300,
    STAT_MAX = 255,
    OVERLONG_CHARS = KEYWIRE_STRING_SCRATCH + 4,
    PEM_LINE = 65,
    TEXT_ROOM = 1024,
    EXPONENT_OF_FOUR_BYTES = 0x01000101
};

static const char rsa_e[] = "\"kty\":\"RSA\",\"e\":\"AQAB\"";

static keywire_store_t g_store;
static keywire_doc_stats_t g_stats;
static uint8_t g_modulus[MODULUS_ROOM];
static char g_text[TEXT_ROOM];
static char g_plain[TEXT_ROOM];

static keywire_doc_rc_t parse(core_str_t body) { return kwfx_parse(body, &g_store, &g_stats); }

static void expect_skipped(ctest_t *t, core_str_t body) {
    CHECK_EQ_I64(t, parse(body), KEYWIRE_E_NO_KEYS);
    CHECK_EQ_U64(t, g_stats.skipped, 1);
    CHECK_EQ_U64(t, g_stats.usable, 0);
}

static void expect_kept(ctest_t *t, core_str_t body) {
    CHECK_EQ_I64(t, parse(body), KEYWIRE_OK);
    CHECK_EQ_U64(t, g_stats.usable, 1);
    CHECK_EQ_U64(t, g_stats.skipped, 0);
}

static core_str_t two_keys_where_second_has(const char *rest) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_key(b, "other", kwfx_modulus_2048_other(), rsa_e);
    kwfx_put(b, ",");
    kwfx_put_key(b, "this", kwfx_modulus_2048(), rest);
    kwfx_put(b, "]}");
    return kwfx_text();
}

static void t_a_key_type_other_than_rsa_is_skipped(ctest_t *t) {
    core_str_t n = kwfx_modulus_2048();
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"EC\",\"e\":\"AQAB\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"rsa\",\"e\":\"AQAB\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA \",\"e\":\"AQAB\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"e\":\"AQAB\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":null,\"e\":\"AQAB\""));
}

static void t_an_algorithm_other_than_rs256_is_skipped(ctest_t *t) {
    core_str_t n = kwfx_modulus_2048();
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":\"RS384\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":\"PS256\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":\"rs256\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":\"none\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"alg\":[\"RS256\"]"));
}

static void t_a_use_other_than_sig_is_skipped(ctest_t *t) {
    core_str_t n = kwfx_modulus_2048();
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"use\":\"enc\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQAB\",\"use\":true"));
}

static core_str_t doc_with_kid_of(size_t len, char fill) {
    char kid[KID_ROOM];
    size_t n = len < sizeof kid ? len : sizeof kid - 1;
    memset(kid, fill, n);
    kid[n] = 0;
    return kwfx_one_key_doc(kid, kwfx_modulus_2048(), rsa_e);
}

static void t_a_kid_of_128_printable_bytes_is_kept_and_129_is_skipped(ctest_t *t) {
    expect_kept(t, doc_with_kid_of(KEYWIRE_KID_BYTES, '~'));
    CHECK_EQ_U64(t, g_store.key[0].kid_len, KEYWIRE_KID_BYTES);
    expect_skipped(t, doc_with_kid_of(KEYWIRE_KID_BYTES + 1, '!'));
}

static void t_a_kid_that_is_empty_or_not_printable_ascii_is_skipped(ctest_t *t) {
    core_str_t n = kwfx_modulus_2048();
    expect_skipped(t, kwfx_one_key_doc("5c1f 0e7a", n, rsa_e));
    expect_skipped(t, kwfx_one_key_doc("", n, rsa_e));
    expect_skipped(t, kwfx_one_key_doc("k\\u007f", n, rsa_e));
    expect_skipped(t, kwfx_one_key_doc("k\\u0000", n, rsa_e));
    expect_skipped(t, kwfx_one_key_doc("k\\t", n, rsa_e));
    expect_skipped(t, kwfx_one_key_doc("\xc3\xa9", n, rsa_e));
    expect_kept(t, kwfx_one_key_doc("!~", n, rsa_e));
}

static core_str_t doc_with_member_texts(const char *kid_value, core_str_t n_text) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[{\"kid\":");
    kwfx_put(b, kid_value);
    kwfx_put(b, ",\"kty\":\"RSA\",\"e\":\"AQAB\",\"n\":\"");
    core_buf_put_str(b, n_text);
    kwfx_put(b, "\"}]}");
    return kwfx_text();
}

static core_str_t modulus_text(char *room, size_t cap) {
    core_buf_t b;
    if (!core_buf_init(&b, room, cap)) {
        return (core_str_t){NULL, 0};
    }
    kwfx_put_b64(&b, kwfx_modulus_2048());
    return core_buf_overflow(&b) ? (core_str_t){NULL, 0} : core_buf_str(&b);
}

static void t_a_kid_that_is_not_a_string_is_skipped(ctest_t *t) {
    core_str_t text = modulus_text(g_text, sizeof g_text);
    expect_kept(t, doc_with_member_texts("\"k\"", text));
    expect_skipped(t, doc_with_member_texts("7", text));
    expect_skipped(t, doc_with_member_texts("[\"k\"]", text));
    expect_skipped(t, doc_with_member_texts("{\"k\":\"k\"}", text));
    expect_skipped(t, doc_with_member_texts("null", text));
}

static core_str_t modulus_variant(core_str_t n, size_t lead_zeros, size_t drop_first, uint8_t last_xor) {
    size_t len = lead_zeros + n.len - drop_first;
    memset(g_modulus, 0, sizeof g_modulus);
    memcpy(g_modulus + lead_zeros, n.ptr + drop_first, n.len - drop_first);
    g_modulus[len - 1] ^= last_xor;
    return (core_str_t){(const char *)g_modulus, len};
}

static void t_a_modulus_rs256_refuses_is_skipped(ctest_t *t) {
    core_str_t n = kwfx_modulus_2048();
    expect_skipped(t, kwfx_one_key_doc("k", modulus_variant(n, 1, 0, 0), rsa_e));
    expect_skipped(t, kwfx_one_key_doc("k", modulus_variant(n, 0, 1, 0), rsa_e));
    expect_skipped(t, kwfx_one_key_doc("k", modulus_variant(n, 0, 0, 1), rsa_e));
    expect_kept(t, kwfx_one_key_doc("k", modulus_variant(n, 0, 0, 0), rsa_e));
}

static core_str_t doc_with_modulus_text_changed(size_t at, char byte, const char *tail) {
    core_str_t text = modulus_text(g_plain, sizeof g_plain);
    size_t len = text.len;
    memcpy(g_text, text.ptr, len);
    if (at < len) {
        g_text[at] = byte;
    }
    memcpy(g_text + len, tail, strlen(tail));
    return doc_with_member_texts("\"k\"", (core_str_t){g_text, len + strlen(tail)});
}

static void t_a_modulus_that_is_not_unpadded_base64url_is_skipped(ctest_t *t) {
    size_t last = kwfx_b64_len(kwfx_modulus_2048().len) - 1;
    expect_kept(t, doc_with_modulus_text_changed(SIZE_MAX, 0, ""));
    expect_skipped(t, doc_with_modulus_text_changed(0, '+', ""));
    expect_skipped(t, doc_with_modulus_text_changed(1, '/', ""));
    expect_skipped(t, doc_with_modulus_text_changed(2, ' ', ""));
    expect_skipped(t, doc_with_modulus_text_changed(SIZE_MAX, 0, "=="));
    expect_skipped(t, doc_with_modulus_text_changed(SIZE_MAX, 0, "AAA"));
    expect_skipped(t, doc_with_modulus_text_changed(last, 'B', ""));
}

static void t_a_modulus_longer_than_the_string_scratch_is_skipped(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[{\"kid\":\"k\",\"kty\":\"RSA\",\"e\":\"AQAB\",\"n\":\"");
    for (size_t at = 0; at < OVERLONG_CHARS; at++) {
        core_buf_put_char(b, 'A');
    }
    kwfx_put(b, "\"}]}");
    expect_skipped(t, kwfx_text());
}

static void t_an_exponent_rs256_refuses_is_skipped(ctest_t *t) {
    core_str_t n = kwfx_modulus_2048();
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQA\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AAEAAQ\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQABAQAB\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQ\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQAB=\""));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":65537"));
    expect_skipped(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\""));
    expect_kept(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"Aw\""));
    CHECK_EQ_U64(t, g_store.key[0].key.e, 3);
    expect_kept(t, kwfx_one_key_doc("k", n, "\"kty\":\"RSA\",\"e\":\"AQABAQ\""));
    CHECK_EQ_U64(t, g_store.key[0].key.e, EXPONENT_OF_FOUR_BYTES);
}

static void t_five_usable_keys_keep_four_and_drop_one(ctest_t *t) {
    static const char *const kids[] = {"k1", "k2", "k3", "k4", "k1"};
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    for (size_t at = 0; at < sizeof kids / sizeof kids[0]; at++) {
        kwfx_put(b, at == 0 ? "" : ",");
        kwfx_put_rsa_key(b, kids[at], at % 2 == 0 ? kwfx_modulus_2048() : kwfx_modulus_4096());
    }
    kwfx_put(b, ",{\"kty\":\"EC\"}]}");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_OK);
    CHECK_EQ_U64(t, g_store.n_keys, KEYWIRE_KEYS_CAP);
    CHECK_EQ_MEM(t, g_store.key[3].kid, g_store.key[3].kid_len, "k4", 2);
    CHECK_EQ_U64(t, g_store.key[3].key.n_len, kwfx_modulus_4096().len);
    CHECK_EQ_U64(t, g_stats.usable, KEYWIRE_KEYS_CAP);
    CHECK_EQ_U64(t, g_stats.dropped, 1);
    CHECK_EQ_U64(t, g_stats.skipped, 1);
}

static void t_a_fifth_key_that_is_not_usable_is_skipped_not_dropped(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    for (int at = 0; at < KEYWIRE_KEYS_CAP; at++) {
        char kid[2] = {(char)('a' + at), 0};
        kwfx_put_rsa_key(b, kid, kwfx_modulus_2048());
        kwfx_put(b, ",");
    }
    kwfx_put_key(b, "e", kwfx_modulus_2048(), "\"kty\":\"RSA\",\"e\":\"AQA\"");
    kwfx_put(b, "]}");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_OK);
    CHECK_EQ_U64(t, g_stats.dropped, 0);
    CHECK_EQ_U64(t, g_stats.skipped, 1);
}

static void t_skipped_keys_are_counted_up_to_255(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    for (int at = 0; at < MANY_JWKS; at++) {
        kwfx_put(b, at == 0 ? "{}" : ",{}");
    }
    kwfx_put(b, "]}");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_E_NO_KEYS);
    CHECK_EQ_U64(t, g_stats.skipped, STAT_MAX);
}

static void put_pem_of(core_buf_t *b, int bytes) {
    for (int at = 0; at < bytes; at++) {
        kwfx_put(b, at % PEM_LINE == PEM_LINE - 1 ? "\\n" : "M");
    }
}

static void t_certificates_of_3_kb_are_validated_and_ignored(ctest_t *t) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"public_cert\":{\"kid\":\"k\",\"cert\":\"-----BEGIN CERTIFICATE-----\\n");
    put_pem_of(b, PEM_BYTES);
    kwfx_put(b, "\"},\"keys\":[");
    kwfx_put_key(b, "k", kwfx_modulus_2048(), "\"kty\":\"RSA\",\"e\":\"AQAB\",\"x5c\":[\"");
    put_pem_of(b, PEM_BYTES);
    kwfx_put(b, "\"]}],\"public_certs\":[{\"cert\":\"");
    put_pem_of(b, PEM_BYTES);
    kwfx_put(b, "\xc3\"}]}");
    CHECK_EQ_I64(t, parse(kwfx_text()), KEYWIRE_E_JSON);
    core_buf_truncate(b, core_buf_len(b) - 5);
    kwfx_put(b, "\"}]}");
    expect_kept(t, kwfx_text());
}

static void t_members_not_named_are_ignored_whatever_their_type(ctest_t *t) {
    const char *rest = "\"kty\":\"RSA\",\"e\":\"AQAB\",\"x\":{\"kid\":[1,{\"n\":2}]},\"y\":null";
    CHECK_EQ_I64(t, parse(two_keys_where_second_has(rest)), KEYWIRE_OK);
    CHECK_EQ_U64(t, g_stats.usable, 2);
    rest = "\"kty\":\"RSA\",\"e\":\"AQAB\",\"z\":-1.5e3,\"w\":false";
    expect_kept(t, kwfx_one_key_doc("k", kwfx_modulus_2048(), rest));
}

CTEST_SUITE("keywire_skip", {"a_key_type_other_than_rsa_is_skipped", t_a_key_type_other_than_rsa_is_skipped},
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
