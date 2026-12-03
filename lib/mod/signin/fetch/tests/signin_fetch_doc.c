#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/fetch/tests/signin_fetch_doc.h"

static const char base64url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

void signin_fetch_doc_begin(signin_fetch_doc *doc) {
    doc->bytes = 0;
    doc->overflow = false;
}

static void put_bytes(signin_fetch_doc *doc, const char *bytes, uint32_t count) {
    if (doc->overflow || count > SIGNIN_FETCH_DOC_MAX - doc->bytes) {
        doc->overflow = true;
        return;
    }
    memcpy(doc->text + doc->bytes, bytes, count);
    doc->bytes += count;
}

void signin_fetch_doc_put(signin_fetch_doc *doc, const char *text) {
    put_bytes(doc, text, (uint32_t)strlen(text));
}

void signin_fetch_doc_modulus(uint32_t seed, uint8_t *modulus) {
    for (uint32_t index = 0; index < SIGNIN_FETCH_DOC_MODULUS; index++) {
        modulus[index] = (uint8_t)(seed * 37u + index * 11u + 5u);
    }
    modulus[0] = (uint8_t)(0xC1u + seed % 16u);
    modulus[SIGNIN_FETCH_DOC_MODULUS - 1u] |= 1u;
}

static void put_group(signin_fetch_doc *doc, const uint8_t *raw, uint32_t count) {
    char out[4];
    uint32_t value = (uint32_t)raw[0] << 16;
    if (count > 1u) value |= (uint32_t)raw[1] << 8;
    if (count > 2u) value |= raw[2];
    out[0] = base64url[(value >> 18) & 63u];
    out[1] = base64url[(value >> 12) & 63u];
    out[2] = base64url[(value >> 6) & 63u];
    out[3] = base64url[value & 63u];
    put_bytes(doc, out, count + 1u);
}

static void put_base64url(signin_fetch_doc *doc, const uint8_t *raw, uint32_t count) {
    for (uint32_t offset = 0; offset < count; offset += 3u) {
        put_group(doc, raw + offset, count - offset < 3u ? count - offset : 3u);
    }
}

void signin_fetch_doc_key(signin_fetch_doc *doc, const char *kid, uint32_t seed) {
    uint8_t modulus[SIGNIN_FETCH_DOC_MODULUS];
    signin_fetch_doc_modulus(seed, modulus);
    signin_fetch_doc_put(doc, "{\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"kid\":\"");
    signin_fetch_doc_put(doc, kid);
    signin_fetch_doc_put(doc, "\",\"n\":\"");
    put_base64url(doc, modulus, sizeof modulus);
    signin_fetch_doc_put(doc, "\",\"e\":\"AQAB\"}");
}

void signin_fetch_doc_end(signin_fetch_doc *doc) {
    signin_fetch_doc_put(doc, "]}");
}

void signin_fetch_doc_of(signin_fetch_doc *doc, const char *const *kids, uint32_t count) {
    signin_fetch_doc_begin(doc);
    signin_fetch_doc_put(doc, "{\"keys\":[");
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0u) signin_fetch_doc_put(doc, ",");
        signin_fetch_doc_key(doc, kids[index], index + 1u);
    }
    signin_fetch_doc_end(doc);
}

void signin_fetch_doc_padded(signin_fetch_doc *doc, uint32_t bytes) {
    static const char *const kids[] = {"pad-1"};
    signin_fetch_doc_of(doc, kids, 1);
    while (!doc->overflow && doc->bytes < bytes) put_bytes(doc, " ", 1);
}
