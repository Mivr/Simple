/* Tests for hmac.h: outputs pinned before T538c (the key wipes). The tables below were computed with the code as it was before
 * the wipes and committed as data; every function must still give exactly these results. Public header only. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hmac/hmac.h"

typedef struct tag_row {
    size_t key_len;
    unsigned key_seed;
    size_t msg_len;
    unsigned msg_seed;
    const char *tag_hex;
} tag_row;

/* Key and message bytes come from fill_bytes(len, seed); a row of length 0 is passed as NULL. */
static const tag_row TAG_ROWS[] = {
    {0, 0U, 0, 0U, "b613679a0814d9ec772f95d778c35fc5ff1697c493715653c6c712144292c5ad"},
    {1, 1U, 0, 0U, "82c1c2fe81dc50a68db2eef17bfa067938069edc93ecb17c6bebc5f0d3ec7f84"},
    {4, 2U, 28, 3U, "b8441ee325dbb0ecb7f8f57b326f7fa0a22afe3934778c21d2a70bd9aa47eaf6"},
    {20, 4U, 8, 5U, "5307067e57d08464f820a5faf8681c6592e2f7aa6977dd1f15b8707c9e8cfe53"},
    {32, 6U, 100, 7U, "90eafe0e0bb9bf06c0132682ab9d07768438034ea764bbf00b0fe702895ce3b3"},
    {63, 8U, 64, 9U, "809692e344a7300222732c371be892585a93a04ad6b532eaacb228f386f4f68c"},
    {64, 10U, 1, 11U, "dc1c267ce4f240d59299755dbae7bc5b7a9f4b74f8c05a4919a6775513b34303"},
    {65, 12U, 63, 13U, "7f417674479c32efe4711a61c4755dae491c5cb95276f654c6b7825fc891249d"},
    {131, 14U, 54, 15U, "0a2c1a24b1830ee7d374c8ec2686a60c71d60fbb857f309f4d6a53de8d1de0bf"},
    {200, 16U, 300, 17U, "0ebd3e7b02254f674602ed6672d00c3669e524920fa3c1b00c67dd8d346cfff9"},
    {16, 255U, 65, 254U, "d595dfb9ce29084485e27baf15831b3a1a07aa10da5a36860a6657f1230b5495"},
};

typedef struct hex_row {
    const char *text;
    size_t length;
    int accepted;
    const char *bytes_hex;
} hex_row;

/* Refused rows leave the output as it was: 32 bytes of 0xC3. */
static const hex_row HEX_ROWS[] = {
    {"5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", 64, 1, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"},
    {"5BDCC146BF60754E6A042426089575C75A003F089D2739839DEC58B964EC3843", 64, 1, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"},
    {"5bDcC146Bf60754e6A042426089575C75a003F089d2739839DeC58b964eC3843", 64, 1, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"},
    {"0000000000000000000000000000000000000000000000000000000000000000", 64, 1, "0000000000000000000000000000000000000000000000000000000000000000"},
    {"ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff", 64, 1, "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"},
    {"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f", 64, 1, "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"},
    {"g000000000000000000000000000000000000000000000000000000000000000", 64, 0, "c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3"},
    {"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdeg", 64, 0, "c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3"},
    {"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcde", 63, 0, "c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3"},
    {"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0", 65, 0, "c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3"},
    {"000000000000000000000000000000000000000000000000000000000000000 ", 64, 0, "c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3"},
};

static uint8_t KEY[256];
static uint8_t MSG[400];
static uint8_t OUT[32];
static char TEXT[65];

static void fill_bytes(uint8_t *bytes, size_t length, unsigned seed) {
    for (size_t i = 0; i < length; i++) {
        bytes[i] = (uint8_t)(seed * 31u + i * 7u + (i >> 3) * 13u);
    }
}

static const char *to_hex(const uint8_t *bytes) {
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < 32; i++) {
        TEXT[2 * i] = digits[bytes[i] >> 4];
        TEXT[2 * i + 1] = digits[bytes[i] & 15];
    }
    TEXT[64] = '\0';
    return TEXT;
}

static bool run_row(const tag_row *row, uint8_t out[32]) {
    fill_bytes(KEY, row->key_len, row->key_seed);
    fill_bytes(MSG, row->msg_len, row->msg_seed);
    return hmac_sha256(row->key_len ? KEY : NULL, row->key_len, row->msg_len ? MSG : NULL, row->msg_len, out);
}

static void t_hmac_sha256_gives_the_pinned_tag_for_every_row(ctest_t *t) {
    for (size_t r = 0; r < sizeof TAG_ROWS / sizeof TAG_ROWS[0]; r++) {
        memset(OUT, 0xC3, sizeof OUT);
        CHECK(t, run_row(&TAG_ROWS[r], OUT));
        CHECK(t, strcmp(to_hex(OUT), TAG_ROWS[r].tag_hex) == 0);
    }
}

static void unhex(const char *text, uint8_t bytes[32]) {
    for (size_t i = 0; i < 32; i++) {
        unsigned high = (unsigned)(text[2 * i] <= '9' ? text[2 * i] - '0' : text[2 * i] - 'a' + 10);
        unsigned low = (unsigned)(text[2 * i + 1] <= '9' ? text[2 * i + 1] - '0' : text[2 * i + 1] - 'a' + 10);
        bytes[i] = (uint8_t)(high * 16 + low);
    }
}

static void t_hmac_sha256_verify_gives_the_pinned_answers_for_every_row(ctest_t *t) {
    static uint8_t tag[32];
    for (size_t r = 0; r < sizeof TAG_ROWS / sizeof TAG_ROWS[0]; r++) {
        const tag_row *row = &TAG_ROWS[r];
        fill_bytes(KEY, row->key_len, row->key_seed);
        fill_bytes(MSG, row->msg_len, row->msg_seed);
        unhex(row->tag_hex, tag);
        CHECK(t, hmac_sha256_verify(row->key_len ? KEY : NULL, row->key_len, row->msg_len ? MSG : NULL, row->msg_len, tag, 32));
        CHECK(t, !hmac_sha256_verify(row->key_len ? KEY : NULL, row->key_len, row->msg_len ? MSG : NULL, row->msg_len, tag, 31));
        tag[r % 32] ^= 0x01;
        CHECK(t, !hmac_sha256_verify(row->key_len ? KEY : NULL, row->key_len, row->msg_len ? MSG : NULL, row->msg_len, tag, 32));
    }
}

static void t_hmac_hex_decode_gives_the_pinned_result_for_every_row(ctest_t *t) {
    for (size_t r = 0; r < sizeof HEX_ROWS / sizeof HEX_ROWS[0]; r++) {
        memset(OUT, 0xC3, sizeof OUT);
        CHECK(t, hmac_hex_decode(HEX_ROWS[r].text, HEX_ROWS[r].length, OUT) == (HEX_ROWS[r].accepted != 0));
        CHECK(t, strcmp(to_hex(OUT), HEX_ROWS[r].bytes_hex) == 0);
    }
}

CTEST_SUITE("hmac_pinned",
    {"hmac_sha256_gives_the_pinned_tag_for_every_row", t_hmac_sha256_gives_the_pinned_tag_for_every_row},
    {"hmac_sha256_verify_gives_the_pinned_answers_for_every_row", t_hmac_sha256_verify_gives_the_pinned_answers_for_every_row},
    {"hmac_hex_decode_gives_the_pinned_result_for_every_row", t_hmac_hex_decode_gives_the_pinned_result_for_every_row})
