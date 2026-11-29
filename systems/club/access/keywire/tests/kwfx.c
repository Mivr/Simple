#include <stddef.h>
#include <stdint.h>
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/club/access/keywire/keywire.h"

enum { GROUP_BYTES = 3, SEXTET_BITS = 6, SEXTET_MASK = 0x3F, BYTE_BITS = 8, DOC_ROOM = KEYWIRE_DOC_MAX + 4096 };

static const char url_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

const char kwfx_rsa_members[] = "\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"e\":\"AQAB\"";

void kwfx_put_b64(core_buf_t *b, core_str_t raw);
size_t kwfx_b64_len(size_t raw_len);
void kwfx_put_key(core_buf_t *b, const char *kid, core_str_t n, const char *rest);
void kwfx_put_rsa_key(core_buf_t *b, const char *kid, core_str_t n);
void kwfx_put(core_buf_t *b, const char *text);
core_buf_t *kwfx_doc(void);
core_str_t kwfx_text(void);
keywire_doc_rc_t kwfx_parse(core_str_t body, keywire_store_t *store, keywire_doc_stats_t *stats);
keywire_doc_rc_t kwfx_parse_text(const char *text, keywire_store_t *store, keywire_doc_stats_t *stats);
core_str_t kwfx_one_key_doc(const char *kid, core_str_t n, const char *rest);
core_str_t kwfx_example(void);
core_str_t kwfx_modulus_2048(void);
core_str_t kwfx_modulus_2048_other(void);

static char doc_room[DOC_ROOM];
static core_buf_t doc_buf;
static _Alignas(16) uint8_t doc_scratch[KEYWIRE_SCRATCH_BYTES];

static void put_group(core_buf_t *b, const uint8_t *bytes, size_t n) {
    uint32_t bits = 0;
    size_t chars = n + 1;
    for (size_t at = 0; at < GROUP_BYTES; at++) {
        bits = (bits << BYTE_BITS) | (at < n ? bytes[at] : 0u);
    }
    for (size_t at = 0; at < chars; at++) {
        size_t shift = (GROUP_BYTES * BYTE_BITS) - SEXTET_BITS * (at + 1);
        core_buf_put_char(b, url_alphabet[(bits >> shift) & SEXTET_MASK]);
    }
}

void kwfx_put_b64(core_buf_t *b, core_str_t raw) {
    const uint8_t *bytes = (const uint8_t *)raw.ptr;
    for (size_t at = 0; at < raw.len; at += GROUP_BYTES) {
        size_t n = raw.len - at < GROUP_BYTES ? raw.len - at : GROUP_BYTES;
        put_group(b, bytes + at, n);
    }
}

size_t kwfx_b64_len(size_t raw_len) {
    size_t tail = raw_len % GROUP_BYTES;
    return raw_len / GROUP_BYTES * (GROUP_BYTES + 1) + (tail == 0 ? 0 : tail + 1);
}

void kwfx_put_key(core_buf_t *b, const char *kid, core_str_t n, const char *rest) {
    kwfx_put(b, "{\"kid\":\"");
    kwfx_put(b, kid);
    kwfx_put(b, "\",\"n\":\"");
    kwfx_put_b64(b, n);
    core_buf_put_char(b, '"');
    if (rest[0] != 0) {
        core_buf_put_char(b, ',');
        kwfx_put(b, rest);
    }
    core_buf_put_char(b, '}');
}

void kwfx_put_rsa_key(core_buf_t *b, const char *kid, core_str_t n) { kwfx_put_key(b, kid, n, kwfx_rsa_members); }

void kwfx_put(core_buf_t *b, const char *text) { core_buf_put_str(b, core_str_from_cstr(text)); }

core_buf_t *kwfx_doc(void) { return core_buf_init(&doc_buf, doc_room, sizeof doc_room) ? &doc_buf : NULL; }

core_str_t kwfx_text(void) {
    if (core_buf_overflow(&doc_buf)) {
        return (core_str_t){NULL, 1};
    }
    return core_buf_str(&doc_buf);
}

keywire_doc_rc_t kwfx_parse(core_str_t body, keywire_store_t *store, keywire_doc_stats_t *stats) {
    return keywire_parse_doc(body, doc_scratch, sizeof doc_scratch, store, stats);
}

keywire_doc_rc_t kwfx_parse_text(const char *text, keywire_store_t *store, keywire_doc_stats_t *stats) {
    return kwfx_parse(core_str_from_cstr(text), store, stats);
}

core_str_t kwfx_one_key_doc(const char *kid, core_str_t n, const char *rest) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_key(b, kid, n, rest);
    kwfx_put(b, "]}");
    return kwfx_text();
}

core_str_t kwfx_example(void) {
    core_buf_t *b = kwfx_doc();
    kwfx_put(b, "{\"keys\":[");
    kwfx_put_rsa_key(b, "5c1f0e7a", kwfx_modulus_2048());
    kwfx_put(b, ",\n         ");
    kwfx_put_rsa_key(b, "9d22a6b1", kwfx_modulus_2048_other());
    kwfx_put(b, "],\n \"public_cert\":{\"kid\":\"5c1f0e7a\",\"cert\":\"-----BEGIN CERTIFICATE-----\\nMIIB\\n\"},");
    kwfx_put(b, "\n \"public_certs\":[{\"kid\":\"5c1f0e7a\",\"cert\":\"MIIB\"},");
    kwfx_put(b, "{\"kid\":\"9d22a6b1\",\"cert\":\"MIIC\"}]}");
    return kwfx_text();
}
