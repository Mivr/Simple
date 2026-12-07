#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"

enum { COPY_ROOM = 8192, OVERSIZED_BYTES = 520, OVERLONG_BYTES = 800, PATTERN_STEP = 37 };

typedef core_str_t (*seed_builder_t)(void);

typedef struct seed_t {
    seed_builder_t build;
    keyset_doc_rc_t expected;
} seed_t;

static char seed_copy[COPY_ROOM];
static uint8_t big_modulus[OVERLONG_BYTES];

static core_str_t four_sizes_and_extras(void) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"public_certs\":[{\"kid\":\"a\",\"cert\":\"MIIB\\nAA==\"}],");
    ksfx_put(doc, "\"keys\":[{\"kty\":\"EC\",\"crv\":\"P-256\"},");
    ksfx_put_rsa_key(doc, "k2048", ksfx_modulus_2048());
    ksfx_put(doc, ",");
    ksfx_put_key(doc, "k3072", ksfx_modulus_3072(), "\"kty\":\"RSA\",\"e\":\"AQAB\",\"x\":[1,{\"y\":null}]");
    ksfx_put(doc, ",");
    ksfx_put_key(doc, "k4096", ksfx_modulus_4096(), "\"e\":\"AQAB\",\"kty\":\"RSA\",\"use\":\"sig\"");
    ksfx_put(doc, ",");
    ksfx_put_key(doc, "other", ksfx_modulus_2048_other(), "\"kty\":\"RSA\",\"e\":\"Aw\",\"alg\":\"RS256\"");
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "k2048", ksfx_modulus_4096());
    ksfx_put(doc, "]}");
    return ksfx_text();
}

static core_str_t one_key_with_escapes(void) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, " {\"k\\u0065ys\" : [ ");
    ksfx_put_key(doc, "k\\/1", ksfx_modulus_2048(), "\"kty\":\"RSA\",\"e\":\"AQAB\",\"n2\":-1.5e3,\"w\":true");
    ksfx_put(doc, " ] } ");
    return ksfx_text();
}

static core_str_t duplicate_kids(void) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_rsa_key(doc, "same", ksfx_modulus_2048());
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "same", ksfx_modulus_4096());
    ksfx_put(doc, "]}");
    return ksfx_text();
}

static core_str_t example_cut_in_a_modulus(void) {
    core_str_t example = ksfx_example();
    return (core_str_t){example.ptr, example.len / 3};
}

static core_str_t keys_cut_after_a_whole_key(void) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_rsa_key(doc, "whole", ksfx_modulus_2048());
    ksfx_put(doc, ",");
    return ksfx_text();
}

static core_str_t modulus_of(size_t len) {
    core_str_t pattern = ksfx_modulus_4096();
    for (size_t index = 0; index < len; index++) {
        big_modulus[index] = (uint8_t)pattern.ptr[(index * PATTERN_STEP) % pattern.len];
    }
    big_modulus[len - 1] |= 1u;
    return (core_str_t){(const char *)big_modulus, len};
}

static core_str_t oversized_keys_beside_a_good_one(void) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_rsa_key(doc, "over", modulus_of(OVERSIZED_BYTES));
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "overlong", modulus_of(OVERLONG_BYTES));
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "good", ksfx_modulus_2048());
    ksfx_put(doc, "]}");
    return ksfx_text();
}

static core_str_t duplicate_kid_after_a_skipped_key(void) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_key(doc, "twin", ksfx_modulus_2048(), "\"kty\":\"EC\",\"e\":\"AQAB\"");
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "twin", ksfx_modulus_2048_other());
    ksfx_put(doc, ",");
    ksfx_put_rsa_key(doc, "twin", ksfx_modulus_3072());
    ksfx_put(doc, "]}");
    return ksfx_text();
}

static core_str_t example_nested(size_t depth) {
    core_str_t example = ksfx_example();
    size_t len = example.len < sizeof seed_copy ? example.len : 1;
    core_buf_t *doc;
    memcpy(seed_copy, example.ptr, len);
    doc = ksfx_doc();
    ksfx_put(doc, "{\"deep\":");
    for (size_t index = 1; index < depth; index++) {
        core_buf_put_char(doc, '[');
    }
    for (size_t index = 1; index < depth; index++) {
        core_buf_put_char(doc, ']');
    }
    core_buf_put_char(doc, ',');
    core_buf_put(doc, seed_copy + 1, len - 1);
    return ksfx_text();
}

static core_str_t nested_to_the_limit(void) { return example_nested(KEYSET_DEPTH_MAX); }

static core_str_t nested_past_the_limit(void) { return example_nested(KEYSET_DEPTH_MAX + 1); }

static const seed_t seeds[KSFX_SEEDS] = {
    {ksfx_example, KEYSET_OK},
    {four_sizes_and_extras, KEYSET_OK},
    {one_key_with_escapes, KEYSET_OK},
    {duplicate_kids, KEYSET_E_DUPLICATE_KID},
    {example_cut_in_a_modulus, KEYSET_E_JSON},
    {keys_cut_after_a_whole_key, KEYSET_E_JSON},
    {oversized_keys_beside_a_good_one, KEYSET_OK},
    {duplicate_kid_after_a_skipped_key, KEYSET_E_DUPLICATE_KID},
    {nested_to_the_limit, KEYSET_OK},
    {nested_past_the_limit, KEYSET_E_JSON},
};

core_str_t ksfx_seed(size_t which, keyset_doc_rc_t *expected) {
    const seed_t *seed = &seeds[which % KSFX_SEEDS];
    *expected = seed->expected;
    return seed->build();
}
