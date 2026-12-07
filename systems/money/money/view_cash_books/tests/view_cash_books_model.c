#include "systems/money/money/view_cash_books/tests/view_cash_books_model.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { LAST_DAY = 84005, SLOTS_ENTRIES = 6144, ONE = 1 };

void view_cash_books_model_require(bool holds) {
    if (!holds) abort();
}

static size_t put_bytes(char *out, size_t used, const char *bytes, size_t length) {
    view_cash_books_model_require(used + length < MODEL_TEXT_BYTES);
    memcpy(out + used, bytes, length);
    return used + length;
}

static size_t put_number(char *out, size_t used, unsigned long long value) {
    char digits[24];
    size_t length = 0;
    do {
        digits[length++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0u);
    while (length > 0u) used = put_bytes(out, used, &digits[--length], 1);
    return used;
}

static size_t put_argument(char *out, size_t used, const char **format, va_list *arguments) {
    if (**format == 's') {
        const char *text = va_arg(*arguments, const char *);
        (*format)++;
        return put_bytes(out, used, text, strlen(text));
    }
    if (**format == 'u') {
        (*format)++;
        return put_number(out, used, va_arg(*arguments, unsigned));
    }
    view_cash_books_model_require(format[0][0] == 'l' && format[0][1] == 'l' && format[0][2] == 'u');
    *format += 3;
    return put_number(out, used, va_arg(*arguments, unsigned long long));
}

size_t model_put(char *out, size_t used, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    while (*format != 0) {
        if (*format != '%') {
            used = put_bytes(out, used, format++, 1);
            continue;
        }
        format++;
        if (*format == '%') used = put_bytes(out, used, format++, 1);
        else used = put_argument(out, used, &format, &arguments);
    }
    va_end(arguments);
    return used;
}

size_t view_cash_books_model_date(char *out, size_t used, int64_t night) {
    char shown[EUTIME_DAY_TEXT_BYTES + 1];
    int32_t day = night < 0 ? 0 : (night > LAST_DAY ? LAST_DAY : (int32_t)night);
    size_t length = eutime_day_to_text(day, shown, EUTIME_DAY_TEXT_BYTES);
    memcpy(out + used, shown, length);
    return used + length;
}

size_t model_cents(char *out, size_t used, int64_t cents) {
    uint64_t magnitude = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    used = model_put(out, used, "%s%llu.", cents < 0 ? "-" : "", (unsigned long long)(magnitude / 100u));
    return model_put(out, used, "%u%u", (unsigned)(magnitude % 100u / 10u), (unsigned)(magnitude % 10u));
}

uint32_t model_entries(const money_ledger_shared_ledger *ledger) {
    return ledger->n_entries < SLOTS_ENTRIES ? ledger->n_entries : SLOTS_ENTRIES;
}

uint32_t model_lines(const money_ledger_shared_ledger *ledger) {
    uint32_t counts = ledger->n_counts < LEDGER_SHARED_COUNTS_CAP ? ledger->n_counts : LEDGER_SHARED_COUNTS_CAP;
    return model_entries(ledger) + counts;
}

int32_t model_line_night(const money_ledger_shared_ledger *ledger, uint16_t line) {
    if (line < SLOTS_ENTRIES) return ledger->entries[line].night;
    return line - SLOTS_ENTRIES < LEDGER_SHARED_COUNTS_CAP ? ledger->counts[line - SLOTS_ENTRIES].night : 0;
}

int64_t view_cash_books_model_signed(const money_ledger_shared_record *record) {
    if ((record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return 0;
    return record->direction == LEDGER_SHARED_OUT ? -(int64_t)record->amount_cents : (int64_t)record->amount_cents;
}

int64_t model_balance_after(const money_ledger_shared_ledger *ledger, int64_t night) {
    int64_t balance = 0;
    for (uint32_t slot = 0; slot < model_entries(ledger); slot++) {
        if (ledger->entries[slot].night <= night) balance += view_cash_books_model_signed(&ledger->entries[slot]);
    }
    return balance;
}

int64_t model_balance_before(const money_ledger_shared_ledger *ledger, uint32_t slot) {
    int64_t balance = 0;
    for (uint32_t index = 0; index < slot && index < model_lines(ledger); index++) {
        if (ledger->order[index] < SLOTS_ENTRIES) balance += view_cash_books_model_signed(&ledger->entries[ledger->order[index]]);
    }
    return balance;
}

bool model_valid_read(const money_answered_cash_books *answered) {
    int64_t nights = (int64_t)answered->last_night - answered->first_night + 1;
    if (answered->call.ticket.tool == MONEY_TOOL_GET_CASH_BALANCE) return answered->night >= 0 && answered->night <= MONEY_NIGHT_MAX;
    if (answered->first_night < 0 || answered->last_night > MONEY_NIGHT_MAX || nights < 1 || nights > 366) return false;
    if (answered->call.ticket.tool != MONEY_TOOL_LIST_CASH_LEDGER) return true;
    return answered->kind <= 6 && answered->category <= 10 && answered->direction <= 2;
}

void model_check_read(const model_state *state, const money_answered_cash_books *answered, core_str_t text) {
    view_cash_books_model_require(text.len > 0 && text.len <= 24000 && text.ptr[text.len - 1u] == '\n');
    if (answered->call.ticket.tool == MONEY_TOOL_LIST_CASH_LEDGER) model_check_list(state, answered, text);
    if (answered->call.ticket.tool == MONEY_TOOL_GET_CASH_BALANCE) model_check_balance(state, answered, text);
    if (answered->call.ticket.tool == MONEY_TOOL_GET_CASH_SUMMARY) model_check_summary(state, answered, text);
    if (answered->call.ticket.tool == MONEY_TOOL_LIST_CASH_COUNTS) model_check_counts(state, answered, text);
}
