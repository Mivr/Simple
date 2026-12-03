#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/bankbook/src/bankbook_part.h"

bool bankbook_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t position = 0; position < count; position++) {
        if (byte[position] != 0u) return false;
    }
    return true;
}

bool bankbook_day_ok(int32_t day) {
    return day >= BOOKS_DAY_MIN && day <= BOOKS_DAY_MAX;
}

bool bankbook_within(int64_t value, int64_t limit) {
    return value <= limit && value >= -limit;
}

bool bankbook_active_on(const books_bankbook_account_set *account, int32_t day) {
    if (day < account->opened_day) return false;
    return account->closed_day == 0 || day <= account->closed_day;
}

bool bankbook_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static uint32_t bankbook_clamp(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t bankbook_accounts_used(const bankbook_book *book) {
    return bankbook_clamp(book->n_accounts, BOOKS_ACCOUNTS_MAX);
}

uint32_t bankbook_statements_used(const bankbook_book *book) {
    return bankbook_clamp(book->n_statements, BOOKS_STATEMENTS_MAX);
}

uint32_t bankbook_lines_used(const bankbook_book *book) {
    return bankbook_clamp(book->n_lines, BOOKS_LINES_MAX);
}

uint32_t bankbook_pool_used(const bankbook_book *book) {
    return bankbook_clamp(book->pool_used, BANKBOOK_POOL_BYTES);
}

uint32_t bankbook_closed_used(const bankbook_book *book) {
    return bankbook_clamp(book->n_closed, BANKBOOK_CLOSED_MONTHS);
}

uint32_t bankbook_count_up(uint32_t count) {
    return count < UINT32_MAX ? count + 1u : count;
}

int32_t bankbook_day_or_zero(int32_t day) {
    return day >= 0 && day <= BOOKS_DAY_MAX ? day : 0;
}

uint32_t bankbook_texts_of(const books_bankbook_line_set *line) {
    return (uint32_t)line->name_len + line->reference_len + line->party_account_len;
}
