#include "systems/club/invoices/invtool/src/invtool_internal.h"

enum { CENTS_PER_UNIT = 100, HUNDREDS = 100, TENS = 10 };

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

void invtool_put_cents(core_buf_t *text, int64_t cents) {
    uint64_t size = magnitude(cents);
    if (cents < 0) core_buf_put_char(text, '-');
    core_buf_put_u64(text, size / CENTS_PER_UNIT);
    core_buf_put_char(text, '.');
    core_buf_put_char(text, (char)('0' + (size % CENTS_PER_UNIT) / TENS));
    core_buf_put_char(text, (char)('0' + size % TENS));
}

void invtool_put_euro(core_buf_t *text, int64_t cents) {
    invtool_put_cents(text, cents);
    invtool_put(text, " EUR");
}

void invtool_put_currency(core_buf_t *text, uint16_t currency) {
    core_str_t code = invoices_currency_code(currency);
    if (currency == 0) {
        invtool_put(text, "(currency not read)");
    } else if (code.len > 0) {
        invtool_put_str(text, code);
    } else {
        core_buf_put_char(text, (char)('0' + (currency / HUNDREDS) % TENS));
        core_buf_put_char(text, (char)('0' + (currency / TENS) % TENS));
        core_buf_put_char(text, (char)('0' + currency % TENS));
    }
}

void invtool_put_amount(core_buf_t *text, int64_t cents, uint16_t currency, bool with_euro) {
    int64_t euro = 0;
    invtool_put_cents(text, cents);
    core_buf_put_char(text, ' ');
    invtool_put_currency(text, currency);
    if (!with_euro || currency == INVOICES_CURRENCY_EUR || !invoices_to_euro(cents, currency, &euro)) return;
    invtool_put(text, " (");
    invtool_put_euro(text, euro);
    core_buf_put_char(text, ')');
}
