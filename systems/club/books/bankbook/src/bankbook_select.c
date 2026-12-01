#include <string.h>

#include "systems/club/books/bankbook/src/bankbook_internal.h"

const bankbook_account_t *bankbook_account(const bankbook_slice_t *slice, uint8_t account) {
    if (slice == NULL || account == 0 || account > bankbook_accounts_used(slice)) return NULL;
    return &slice->accounts[account - 1u];
}

size_t bankbook_accounts(const bankbook_slice_t *slice, const bankbook_account_t **out, size_t cap) {
    size_t written = 0;
    if (slice == NULL || out == NULL) return 0;
    while (written < cap && written < bankbook_accounts_used(slice)) {
        out[written] = &slice->accounts[written];
        written++;
    }
    return written;
}

uint8_t bankbook_account_by_label(const bankbook_slice_t *slice, core_str_t label) {
    uint32_t used, position;
    if (slice == NULL || label.ptr == NULL || label.len == 0 || label.len > BANKBOOK_LABEL_MAX) return 0;
    used = bankbook_accounts_used(slice);
    for (position = 0; position < used; position++) {
        const bankbook_account_t *account = &slice->accounts[position];
        if (account->label_len == label.len && memcmp(account->label, label.ptr, label.len) == 0) {
            return (uint8_t)(position + 1u);
        }
    }
    return 0;
}

bool bankbook_active(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day) {
    const bankbook_account_t *held = bankbook_account(slice, account);
    if (held == NULL || from_day > to_day) return false;
    if (to_day < held->opened_day) return false;
    return held->closed_day == 0 || from_day <= held->closed_day;
}

const bankbook_statement_t *bankbook_statement(const bankbook_slice_t *slice, uint16_t statement) {
    if (slice == NULL || statement == 0 || statement > bankbook_statements_used(slice)) return NULL;
    return &slice->statements[statement - 1u];
}

static bool statement_before(const bankbook_slice_t *slice, uint16_t left, uint16_t right) {
    int32_t left_from = slice->statements[left - 1u].from_day;
    int32_t right_from = slice->statements[right - 1u].from_day;
    return left_from < right_from || (left_from == right_from && left < right);
}

static size_t insert_sorted(const bankbook_slice_t *slice, uint16_t *out, size_t count, size_t cap,
                            uint16_t statement) {
    size_t position = count;
    if (count == cap && !statement_before(slice, statement, out[count - 1u])) return count;
    if (count == cap) position = count - 1u;
    while (position > 0 && statement_before(slice, statement, out[position - 1u])) {
        out[position] = out[position - 1u];
        position--;
    }
    out[position] = statement;
    return count < cap ? count + 1u : count;
}

size_t bankbook_statements_of(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day,
                              uint16_t *out, size_t cap) {
    uint32_t used, position;
    size_t count = 0;
    if (slice == NULL || out == NULL || cap == 0 || account == 0 || from_day > to_day) return 0;
    used = bankbook_statements_used(slice);
    for (position = 0; position < used; position++) {
        const bankbook_statement_t *statement = &slice->statements[position];
        if (statement->account != account || statement->from_day > to_day || statement->to_day < from_day) continue;
        count = insert_sorted(slice, out, count, cap, (uint16_t)(position + 1u));
    }
    return count;
}

bool bankbook_statement_done(const bankbook_slice_t *slice, uint16_t statement, uint32_t *lines, int64_t *sum) {
    const bankbook_statement_t *held = bankbook_statement(slice, statement);
    uint32_t used, position;
    if (held == NULL || lines == NULL || sum == NULL) return false;
    *lines = 0;
    *sum = 0;
    used = bankbook_lines_used(slice);
    for (position = 0; position < used; position++) {
        const bankbook_line_t *line = &slice->lines[position].line;
        if (line->account != held->account || line->void_reason != 0) continue;
        if (line->booked_day < held->from_day || line->booked_day > held->to_day) continue;
        *lines += 1u;
        *sum += line->amount_cents;
    }
    return held->void_reason == 0 && *lines == held->n_lines && *sum == held->closing_cents - held->opening_cents;
}

bool bankbook_space(const bankbook_slice_t *slice, bankbook_space_t *out) {
    if (slice == NULL || out == NULL) return false;
    out->accounts_used = bankbook_accounts_used(slice);
    out->accounts_free = BANKBOOK_ACCOUNTS_CAP - out->accounts_used;
    out->statements_used = bankbook_statements_used(slice);
    out->statements_free = BANKBOOK_STATEMENTS_CAP - out->statements_used;
    out->lines_used = bankbook_lines_used(slice);
    out->lines_free = BANKBOOK_LINES_CAP - out->lines_used;
    out->pool_used = bankbook_pool_used(slice);
    out->pool_free = BANKBOOK_POOL_BYTES - out->pool_used;
    return true;
}
