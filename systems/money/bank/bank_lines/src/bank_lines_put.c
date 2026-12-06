#include <stdbool.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/bank/bank_lines/bank_lines.h"

enum { SECONDS_DAY = 86400, NUMBER_BYTES = 8 };

int64_t bank_lines_clamped_moment(int64_t utc) {
    int64_t last = (int64_t)BANK_LINES_LAST_DAY * SECONDS_DAY;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

int64_t bank_lines_sum(int64_t first, int64_t second) {
    if (second > 0 && first > INT64_MAX - second) return INT64_MAX;
    if (second < 0 && first < INT64_MIN - second) return INT64_MIN;
    return first + second;
}

uint32_t bank_lines_limit(uint32_t start) {
    return start + BANK_LINES_TEXT_BUDGET - BANK_LINES_NOT_SHOWN_RESERVE;
}

void bank_lines_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset) {
    rows_unsigned(builder, BANK_LINES_KEY_NUMBER, not_shown);
    rows_literal(builder, " more not shown; call again with offset ");
    rows_unsigned(builder, BANK_LINES_KEY_OFFSET, next_offset);
    rows_literal(builder, ".\n");
}

static bool bank_lines_upper_zero(const uint8_t account[BANK_LINES_ID_BYTES]) {
    for (size_t index = NUMBER_BYTES; index < BANK_LINES_ID_BYTES; index++) {
        if (account[index] != 0u) return false;
    }
    return true;
}

void bank_lines_put_account(rows *builder, const uint8_t account[BANK_LINES_ID_BYTES]) {
    uint64_t number = 0;
    if (!bank_lines_upper_zero(account)) {
        words_put_uuid(builder, BANK_LINES_KEY_ID, account);
        return;
    }
    for (size_t index = 0; index < NUMBER_BYTES; index++) number |= (uint64_t)account[index] << (8u * index);
    rows_unsigned(builder, BANK_LINES_KEY_ID, number);
}
