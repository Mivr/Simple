#include <string.h>

#include "systems/club/books/bankbook/src/bankbook_internal.h"

void bankbook_count_rejected(bankbook_slice_t *slice) {
    if (slice->n_rejected < UINT32_MAX) slice->n_rejected++;
}

static void fold_account(bankbook_slice_t *slice, const ev_t *event) {
    bankbook_account_t account;
    uint32_t used = bankbook_accounts_used(slice);
    if (!ev_get(event, bankbook_row(BANKBOOK_ACCOUNT_SET), &account, sizeof account)) return;
    if (account.account == 0 || account.account > used + 1u || account.account > BANKBOOK_ACCOUNTS_CAP) {
        bankbook_count_rejected(slice);
        return;
    }
    slice->accounts[account.account - 1u] = account;
    if (account.account == used + 1u) slice->n_accounts = used + 1u;
}

static void fold_statement(bankbook_slice_t *slice, const ev_t *event) {
    bankbook_statement_t statement;
    uint32_t used = bankbook_statements_used(slice);
    if (!ev_get(event, bankbook_row(BANKBOOK_STATEMENT_SET), &statement, sizeof statement)) return;
    if (statement.statement == 0 || statement.statement > used + 1u ||
        statement.statement > BANKBOOK_STATEMENTS_CAP) {
        bankbook_count_rejected(slice);
        return;
    }
    if (statement.statement <= used) {
        slice->statements[statement.statement - 1u].file = statement.file;
        return;
    }
    slice->statements[used] = statement;
    slice->n_statements = used + 1u;
}

static void declare_texts(bankbook_slice_t *slice, bankbook_line_rec_t *record) {
    const uint8_t lengths[BANKBOOK_TEXTS] = {record->line.name_len, record->line.reference_len,
                                             record->line.party_account_len};
    uint32_t total = (uint32_t)lengths[0] + lengths[1] + lengths[2];
    uint32_t field;
    if (BANKBOOK_POOL_BYTES - bankbook_pool_used(slice) < total) {
        if (slice->n_refused < UINT32_MAX) slice->n_refused++;
        return;
    }
    for (field = 0; field < BANKBOOK_TEXTS; field++) {
        if (lengths[field] == 0) continue;
        record->refs[field].at = bankbook_pool_used(slice);
        record->refs[field].declared = lengths[field];
        slice->pool_used = bankbook_pool_used(slice) + lengths[field];
    }
}

static void fold_line(bankbook_slice_t *slice, const ev_t *event) {
    bankbook_line_t line;
    bankbook_line_rec_t *record;
    uint32_t used = bankbook_lines_used(slice);
    if (!ev_get(event, bankbook_row(BANKBOOK_LINE_SET), &line, sizeof line)) return;
    if (line.line != 0 && line.line <= used) return;
    if (line.line != used + 1u || line.line > BANKBOOK_LINES_CAP) {
        bankbook_count_rejected(slice);
        return;
    }
    record = &slice->lines[used];
    memset(record, 0, sizeof *record);
    record->line = line;
    declare_texts(slice, record);
    slice->n_lines = used + 1u;
}

void bankbook_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case BANKBOOK_ACCOUNT_SET: fold_account(slice, event); break;
    case BANKBOOK_STATEMENT_SET: fold_statement(slice, event); break;
    case BANKBOOK_LINE_SET: fold_line(slice, event); break;
    case BANKBOOK_TEXT_SET: bankbook_fold_text(slice, event); break;
    case BANKBOOK_REJECTED: bankbook_count_rejected(slice); break;
    case BANKBOOK_VOIDED: bankbook_fold_voided(slice, event); break;
    default: break;
    }
}
