#include <stdint.h>
#include <string.h>

#include "lib/fmt/hmac/hmac.h"
#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

enum { MAC_BYTES = 32, TOKEN_RAW_BYTES = 18, GROUP_RAW = 3, GROUP_TEXT = 4, LETTER_BITS = 6 };

static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static char token_text[D1_REQUEST_TOKEN_TEXT_BYTES + 1];

static void put_group(const uint8_t *raw, char *out) {
    uint32_t bits = (uint32_t)raw[0] << 16 | (uint32_t)raw[1] << 8 | raw[2];
    for (size_t letter = 0; letter < GROUP_TEXT; letter++) {
        out[letter] = alphabet[bits >> (LETTER_BITS * (GROUP_TEXT - 1 - letter)) & 63];
    }
}

const char *fx_contract_token(void) {
    uint8_t key[MAC_BYTES];
    uint8_t mac[MAC_BYTES];
    if (!hmac_hex_decode(fx_manage_key, strlen(fx_manage_key), key)) return "";
    if (!hmac_sha256(key, sizeof key, (const uint8_t *)fx_resv_a, strlen(fx_resv_a), mac)) return "";
    for (size_t group = 0; group < TOKEN_RAW_BYTES / GROUP_RAW; group++) {
        put_group(mac + group * GROUP_RAW, token_text + group * GROUP_TEXT);
    }
    token_text[D1_REQUEST_TOKEN_TEXT_BYTES] = '\0';
    return token_text;
}
