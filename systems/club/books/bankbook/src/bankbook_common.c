#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/bankbook/src/bankbook_internal.h"

const ev_type_t *bankbook_row(uint16_t type_id) {
    size_t row;
    for (row = 0; row < bankbook_n_types; row++) {
        if (bankbook_types[row].id == type_id) return &bankbook_types[row];
    }
    return NULL;
}

bool bankbook_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    size_t position;
    for (position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

bool bankbook_day_ok(int32_t day) {
    return day >= BANKBOOK_DAY_MIN && day <= BANKBOOK_DAY_MAX;
}

bool bankbook_within(int64_t value, int64_t limit) {
    return value <= limit && value >= -limit;
}

bool bankbook_active_on(const bankbook_account_t *account, int32_t day) {
    if (day < account->opened_day) return false;
    return account->closed_day == 0 || day <= account->closed_day;
}

bool bankbook_months_closed(const monthend_slice_t *monthend, int32_t from_day, int32_t to_day) {
    int32_t month = eutime_month_first(from_day);
    while (month != 0 && month <= to_day) {
        if (monthend_month_closed(monthend, month)) return true;
        month = eutime_month_next(month);
    }
    return false;
}

static uint32_t clamp(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

uint32_t bankbook_accounts_used(const bankbook_slice_t *slice) {
    return clamp(slice->n_accounts, BANKBOOK_ACCOUNTS_CAP);
}

uint32_t bankbook_statements_used(const bankbook_slice_t *slice) {
    return clamp(slice->n_statements, BANKBOOK_STATEMENTS_CAP);
}

uint32_t bankbook_lines_used(const bankbook_slice_t *slice) {
    return clamp(slice->n_lines, BANKBOOK_LINES_CAP);
}

uint32_t bankbook_pool_used(const bankbook_slice_t *slice) {
    return clamp(slice->pool_used, BANKBOOK_POOL_BYTES);
}

const bankbook_line_rec_t *bankbook_line_rec(const bankbook_slice_t *slice, uint32_t line) {
    if (slice == NULL || line == 0 || line > bankbook_lines_used(slice)) return NULL;
    return &slice->lines[line - 1u];
}

textparts_state_t bankbook_ref_state(const bankbook_text_ref_t *ref) {
    textparts_state_t state;
    state.len = ref->received;
    state.next_part = ref->next_part;
    state.n_parts = ref->n_parts;
    return state;
}

bool bankbook_ref_complete(const bankbook_text_ref_t *ref) {
    textparts_state_t state = bankbook_ref_state(ref);
    return ref->declared != 0 && textparts_complete(&state) && ref->received == ref->declared;
}

static void append(rx_emit_t *out, const ev_t *input, ev_t *event) {
    event->h.corr = input->h.corr;
    event->h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = *event;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void bankbook_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, bankbook_row(type), payload, bytes)) return;
    append(out, input, &fact);
}

void bankbook_refuse(rx_emit_t *out, const ev_t *command, const bankbook_rejected_t *rejected) {
    bankbook_rejected_t fact = *rejected;
    fact.command = command->h.type;
    fact.reserved = 0;
    bankbook_emit(out, command, BANKBOOK_REJECTED, &fact, sizeof fact);
}

void bankbook_refuse_id(rx_emit_t *out, const ev_t *command, uint32_t id, int32_t day, uint8_t reason) {
    bankbook_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.id = id;
    rejected.day = day;
    rejected.reason = reason;
    bankbook_refuse(out, command, &rejected);
}
