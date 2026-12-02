#include "lib/view/argnum/src/argnum_internal.h"

enum { DECIMAL_BASE = 10 };

bool argnum_digit(char symbol) {
    return symbol >= '0' && symbol <= '9';
}

static size_t digit_run(core_str_t text, size_t start, size_t most, uint64_t *number) {
    size_t position = start;
    while (position < text.len && position - start <= most && argnum_digit(text.ptr[position])) {
        *number = *number * DECIMAL_BASE + (uint64_t)(text.ptr[position] - '0');
        position++;
    }
    return position - start;
}

bool argnum_hundredths(core_str_t text, size_t unit_digits, uint64_t *hundredths) {
    uint64_t units = 0;
    uint64_t fraction = 0;
    size_t decimals = 0;
    size_t used = digit_run(text, 0, unit_digits, &units);
    if (used == 0 || used > unit_digits) return false;
    if (used < text.len && text.ptr[used] == '.') {
        decimals = digit_run(text, used + 1, ARGNUM_DECIMALS_MAX, &fraction);
        if (decimals == 0 || decimals > ARGNUM_DECIMALS_MAX) return false;
        used += 1 + decimals;
    }
    if (used != text.len) return false;
    if (decimals == 1) fraction *= DECIMAL_BASE;
    *hundredths = units * ARGNUM_HUNDREDTHS + fraction;
    return true;
}
