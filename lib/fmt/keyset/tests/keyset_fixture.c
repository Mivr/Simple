#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"

enum { GROUP_BYTES = 3, SEXTET_BITS = 6, SEXTET_MASK = 0x3F, BYTE_BITS = 8, DOC_ROOM = KEYSET_DOC_MAX + 4096 };

static const char url_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static const char rsa_members[] = "\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"e\":\"AQAB\"";

static char doc_room[DOC_ROOM];
static core_buf_t doc_buf;
static _Alignas(16) uint8_t doc_scratch[KEYSET_SCRATCH_BYTES];

static void put_group(core_buf_t *doc, const uint8_t *bytes, size_t count) {
    uint32_t bits = 0;
    size_t chars = count + 1;
    for (size_t index = 0; index < GROUP_BYTES; index++) {
        bits = (bits << BYTE_BITS) | (index < count ? bytes[index] : 0u);
    }
    for (size_t index = 0; index < chars; index++) {
        size_t shift = (GROUP_BYTES * BYTE_BITS) - SEXTET_BITS * (index + 1);
        core_buf_put_char(doc, url_alphabet[(bits >> shift) & SEXTET_MASK]);
    }
}

void ksfx_put_b64(core_buf_t *doc, core_str_t raw) {
    const uint8_t *bytes = (const uint8_t *)raw.ptr;
    for (size_t index = 0; index < raw.len; index += GROUP_BYTES) {
        size_t count = raw.len - index < GROUP_BYTES ? raw.len - index : GROUP_BYTES;
        put_group(doc, bytes + index, count);
    }
}

size_t ksfx_b64_len(size_t raw_len) {
    size_t tail = raw_len % GROUP_BYTES;
    return raw_len / GROUP_BYTES * (GROUP_BYTES + 1) + (tail == 0 ? 0 : tail + 1);
}

void ksfx_put_key(core_buf_t *doc, const char *kid, core_str_t modulus, const char *rest) {
    ksfx_put(doc, "{\"kid\":\"");
    ksfx_put(doc, kid);
    ksfx_put(doc, "\",\"n\":\"");
    ksfx_put_b64(doc, modulus);
    core_buf_put_char(doc, '"');
    if (rest[0] != 0) {
        core_buf_put_char(doc, ',');
        ksfx_put(doc, rest);
    }
    core_buf_put_char(doc, '}');
}

void ksfx_put_rsa_key(core_buf_t *doc, const char *kid, core_str_t modulus) {
    ksfx_put_key(doc, kid, modulus, rsa_members);
}

void ksfx_put(core_buf_t *doc, const char *text) { core_buf_put_str(doc, core_str_from_cstr(text)); }

core_buf_t *ksfx_doc(void) { return core_buf_init(&doc_buf, doc_room, sizeof doc_room) ? &doc_buf : NULL; }

core_str_t ksfx_text(void) {
    if (core_buf_overflow(&doc_buf)) {
        return (core_str_t){NULL, 1};
    }
    return core_buf_str(&doc_buf);
}

keyset_doc_rc_t ksfx_parse(core_str_t body, keyset_store_t *store, keyset_doc_stats_t *stats) {
    return keyset_parse_doc(body, (keyset_scratch_t){doc_scratch, sizeof doc_scratch}, store, stats);
}

keyset_doc_rc_t ksfx_parse_text(const char *text, keyset_store_t *store, keyset_doc_stats_t *stats) {
    return ksfx_parse(core_str_from_cstr(text), store, stats);
}

core_str_t ksfx_one_key_doc(const char *kid, core_str_t modulus, const char *rest) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_key(doc, kid, modulus, rest);
    ksfx_put(doc, "]}");
    return ksfx_text();
}

core_str_t ksfx_example(void) {
    core_buf_t *doc = ksfx_doc();
    ksfx_put(doc, "{\"keys\":[");
    ksfx_put_rsa_key(doc, "5c1f0e7a", ksfx_modulus_2048());
    ksfx_put(doc, ",\n         ");
    ksfx_put_rsa_key(doc, "9d22a6b1", ksfx_modulus_2048_other());
    ksfx_put(doc, "],\n \"public_cert\":{\"kid\":\"5c1f0e7a\",\"cert\":\"-----BEGIN CERTIFICATE-----\\nMIIB\\n\"},");
    ksfx_put(doc, "\n \"public_certs\":[{\"kid\":\"5c1f0e7a\",\"cert\":\"MIIB\"},");
    ksfx_put(doc, "{\"kid\":\"9d22a6b1\",\"cert\":\"MIIC\"}]}");
    return ksfx_text();
}
