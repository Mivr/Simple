#include <string.h>

#include "tools/loggen/src/loggen_format.h"

enum { IBAN_MODULUS = 97, IBAN_CHECK_BASE = 98, EIK_MODULUS = 11, EIK_FIRST = 10000000, EIK_SPAN = 90000000, EIK_NO_DIGIT = 10 };

static uint32_t digit_remainder(uint32_t remainder, uint32_t digit) {
    return (remainder * 10u + digit) % IBAN_MODULUS;
}

static uint32_t letter_remainder(uint32_t remainder, char letter) {
    uint32_t number = 10u + (uint32_t)(letter - 'A');
    return digit_remainder(digit_remainder(remainder, number / 10u), number % 10u);
}

static uint32_t text_remainder(const char *text) {
    uint32_t remainder = 0;
    for (size_t place = 0; text[place] != '\0'; place++) {
        if (text[place] >= 'A' && text[place] <= 'Z') {
            remainder = letter_remainder(remainder, text[place]);
        } else {
            remainder = digit_remainder(remainder, (uint32_t)(text[place] - '0'));
        }
    }
    return remainder;
}

void loggen_put_iban(core_buf_t *out, uint64_t value) {
    char bban[LOGGEN_DIGITS_MAX];
    core_buf_t bban_out;
    uint32_t check;
    core_buf_init(&bban_out, bban, sizeof bban);
    core_buf_put_str(&bban_out, core_str_from_cstr("BNBG966110"));
    loggen_put_padded(&bban_out, value % 100000000u, LOGGEN_IBAN_PART_DIGITS);
    core_buf_put_str(&bban_out, core_str_from_cstr("BG00"));
    check = IBAN_CHECK_BASE - text_remainder(core_buf_cstr(&bban_out));
    core_buf_put_str(out, core_str_from_cstr("BG"));
    loggen_put_padded(out, check, 2);
    core_buf_put_str(out, core_str_from_cstr("BNBG966110"));
    loggen_put_padded(out, value % 100000000u, LOGGEN_IBAN_PART_DIGITS);
}

static uint32_t eik_sum(uint64_t first, uint32_t weight_start) {
    uint64_t rest = first;
    uint32_t sum = 0;
    for (uint32_t place = LOGGEN_EIK_DIGITS; place > 0; place--) {
        sum += (uint32_t)(rest % 10u) * (place - 1u + weight_start);
        rest = rest / 10u;
    }
    return sum;
}

static uint32_t eik_check(uint64_t first) {
    uint32_t check = eik_sum(first, 1) % EIK_MODULUS;
    if (check == EIK_NO_DIGIT) {
        check = eik_sum(first, 3) % EIK_MODULUS;
    }
    return check == EIK_NO_DIGIT ? 0u : check;
}

void loggen_put_eik(core_buf_t *out, uint64_t value) {
    uint64_t first = EIK_FIRST + value % EIK_SPAN;
    loggen_put_padded(out, first, LOGGEN_EIK_DIGITS);
    core_buf_put_u64(out, eik_check(first));
}

void loggen_put_md5(core_buf_t *out, uint64_t seed, uint64_t value) {
    loggen_put_hex(out, value, 8);
    loggen_put_hex(out, loggen_mix(seed, value), 16);
    loggen_put_hex(out, loggen_mix(seed, value + 1u) >> 32, 8);
}
