/* Tests for hmac.h: hmac_hex_decode takes exactly 64 hex digits (either case), refuses everything else and then
 * leaves the output unchanged. Public header only. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hmac/hmac.h"

#define JEFE_LOWER "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"
#define JEFE_UPPER "5BDCC146BF60754E6A042426089575C75A003F089D2739839DEC58B964EC3843"
#define JEFE_MIXED "5bDcC146Bf60754e6A042426089575C75a003F089d2739839DeC58b964eC3843"

static const uint8_t JEFE[32] = {0x5b, 0xdc, 0xc1, 0x46, 0xbf, 0x60, 0x75, 0x4e, 0x6a, 0x04, 0x24,
                                 0x26, 0x08, 0x95, 0x75, 0xc7, 0x5a, 0x00, 0x3f, 0x08, 0x9d, 0x27,
                                 0x39, 0x83, 0x9d, 0xec, 0x58, 0xb9, 0x64, 0xec, 0x38, 0x43};

static const char VALID[] = "0123456789abcdefABCDEF";
static const uint8_t VALUE[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 10, 11, 12, 13, 14, 15};
/* The neighbours of every digit range, and other bytes that are not digits. */
static const char BAD[] = {'/', ':', '@', 'G', '`', 'g', ' ', '\0', 'x', 'X', '-', '+', '\n', (char)0x80, (char)0xFF,
                           (char)0xB0, (char)0xC1};

static char H[80];
static uint8_t OUT[40];

static int untouched(const uint8_t *p, size_t n, uint8_t fill) {
    for (size_t i = 0; i < n; i++)
        if (p[i] != fill) return 0;
    return 1;
}

static void refuse(ctest_t *t, const char *hex, size_t n) {
    memset(OUT, 0xC3, sizeof OUT);
    CHECK(t, !hmac_hex_decode(hex, n, OUT));
    CHECK(t, untouched(OUT, sizeof OUT, 0xC3));
}

static void accept(ctest_t *t, const char *hex, const uint8_t want[32]) {
    memset(OUT, 0xC3, sizeof OUT);
    CHECK(t, hmac_hex_decode(hex, 64, OUT));
    CHECK_EQ_MEM(t, OUT, 32, want, 32);
    CHECK(t, untouched(OUT + 32, sizeof OUT - 32, 0xC3));
}

static void t_lower_upper_mixed(ctest_t *t) {
    accept(t, JEFE_LOWER, JEFE);
    accept(t, JEFE_UPPER, JEFE);
    accept(t, JEFE_MIXED, JEFE);
}

static void t_every_digit_pair_every_position(ctest_t *t) {
    uint8_t want[32];
    for (size_t a = 0; a < sizeof VALUE; a++) {
        for (size_t b = 0; b < sizeof VALUE; b++) {
            memset(H, '0', 64);
            memset(want, 0, sizeof want);
            size_t i = (a * 7 + b) % 32;
            H[2 * i] = VALID[a];
            H[2 * i + 1] = VALID[b];
            want[i] = (uint8_t)(VALUE[a] * 16 + VALUE[b]);
            accept(t, H, want);
        }
    }
}

static void t_all_zero_and_all_ff(ctest_t *t) {
    uint8_t want[32];
    memset(H, '0', 64);
    memset(want, 0x00, 32);
    accept(t, H, want);
    memset(H, 'f', 64);
    memset(want, 0xFF, 32);
    accept(t, H, want);
    memset(H, 'F', 64);
    accept(t, H, want);
}

static void t_bad_character_any_position_refused(ctest_t *t) {
    static const size_t POS[] = {0, 1, 2, 3, 30, 31, 32, 33, 62, 63};
    for (size_t b = 0; b < sizeof BAD; b++) {
        for (size_t p = 0; p < sizeof POS / sizeof POS[0]; p++) {
            memcpy(H, JEFE_LOWER, 64);
            H[POS[p]] = BAD[b];
            refuse(t, H, 64);
        }
    }
}

static void t_wrong_length_refused(ctest_t *t) {
    memcpy(H, JEFE_LOWER, 64);
    memcpy(H + 64, "abcdef0123456789", 16);
    for (size_t n = 0; n <= sizeof H; n++) {
        if (n != 64) refuse(t, H, n);
    }
    refuse(t, H, SIZE_MAX);
    accept(t, H, JEFE);
}

static void t_only_n_bytes_read(ctest_t *t) {
    memcpy(H, JEFE_LOWER, 64);
    memset(H + 64, 'z', sizeof H - 64); /* not NUL-terminated, followed by non-digits */
    accept(t, H, JEFE);
    memset(H + 64, '\0', sizeof H - 64);
    accept(t, H, JEFE);
}

static void t_prefix_and_whitespace_refused(ctest_t *t) {
    char b[70];
    b[0] = '0';
    b[1] = 'x';
    memcpy(b + 2, JEFE_LOWER, 64);
    refuse(t, b, 64);
    refuse(t, b, 66);
    b[0] = ' ';
    memcpy(b + 1, JEFE_LOWER, 64);
    refuse(t, b, 64);
    refuse(t, b, 65);
    memcpy(b, JEFE_LOWER, 64);
    b[64] = '\n';
    refuse(t, b, 65);
    accept(t, b, JEFE);
}

static void t_null_rules(ctest_t *t) {
    refuse(t, NULL, 64);
    refuse(t, NULL, 0);
    CHECK(t, !hmac_hex_decode(JEFE_LOWER, 64, NULL));
    CHECK(t, !hmac_hex_decode(NULL, 64, NULL));
    accept(t, JEFE_LOWER, JEFE);
}

static void t_refused_after_accepted_keeps_output(ctest_t *t) {
    accept(t, JEFE_LOWER, JEFE);
    memcpy(H, JEFE_UPPER, 64);
    H[63] = 'g';
    CHECK(t, !hmac_hex_decode(H, 64, OUT));
    CHECK_EQ_MEM(t, OUT, 32, JEFE, 32);
}

CTEST_SUITE("hmac_hex",
    {"lower_upper_mixed", t_lower_upper_mixed},
    {"every_digit_pair_every_position", t_every_digit_pair_every_position},
    {"all_zero_and_all_ff", t_all_zero_and_all_ff},
    {"bad_character_any_position_refused", t_bad_character_any_position_refused},
    {"wrong_length_refused", t_wrong_length_refused},
    {"only_n_bytes_read", t_only_n_bytes_read},
    {"prefix_and_whitespace_refused", t_prefix_and_whitespace_refused},
    {"null_rules", t_null_rules},
    {"refused_after_accepted_keeps_output", t_refused_after_accepted_keeps_output})
