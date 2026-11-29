#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/hmac/hmac.h"
#include "systems/club/icash/icashwire/src/icashwire_internal.h"

enum {
    TAG_BYTES = 32,
    NONCE_DIGITS_MAX = 20,
    MESSAGE_BYTES = NONCE_DIGITS_MAX + 2 * ICASH_KEY_MAX_BYTES + 1
};

static const char upper_hex[] = "0123456789ABCDEF";

static bool part_ok(core_str_t part) {
    return part.ptr != NULL && part.len > 0 && part.len <= ICASH_KEY_MAX_BYTES;
}

static void tag_to_hex(const uint8_t tag[TAG_BYTES], char hex[ICASH_SIGNATURE_BYTES]) {
    size_t index;
    for (index = 0; index < TAG_BYTES; index++) {
        hex[2 * index] = upper_hex[tag[index] >> 4];
        hex[2 * index + 1] = upper_hex[tag[index] & 0x0Fu];
    }
}

bool icash_sign(core_str_t secret, int64_t nonce, core_str_t warehouse, core_str_t key, char hex[64]) {
    char message[MESSAGE_BYTES];
    uint8_t tag[TAG_BYTES];
    core_buf_t buf;
    core_str_t text;
    if (hex == NULL || nonce <= 0 || secret.ptr == NULL || secret.len == 0) return false;
    if (!part_ok(warehouse) || !part_ok(key) || !core_buf_init(&buf, message, sizeof message)) return false;
    core_buf_put_u64(&buf, (uint64_t)nonce);
    core_buf_put_str(&buf, warehouse);
    core_buf_put_str(&buf, key);
    if (core_buf_overflow(&buf)) return false;
    text = core_buf_str(&buf);
    if (!hmac_sha256((const uint8_t *)secret.ptr, secret.len, (const uint8_t *)text.ptr, text.len, tag)) return false;
    tag_to_hex(tag, hex);
    memset(tag, 0, sizeof tag);
    return true;
}
