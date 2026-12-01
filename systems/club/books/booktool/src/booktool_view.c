#include "systems/club/books/booktool/src/booktool_match.h"

static const char *const void_words[] = {"", "duplicate", "wrong_import", "other"};

static const char *const request_words[] = {"unknown", "requested", "paid", "cancelled"};

static void put_text_part(core_buf_t *text, core_str_t value) {
    if (value.len == 0) return;
    booktool_put(text, " | ");
    core_buf_put_str(text, value);
}

static void put_void_word(core_buf_t *text, uint8_t reason) {
    if (reason < sizeof void_words / sizeof void_words[0]) {
        booktool_put(text, void_words[reason]);
        return;
    }
    booktool_put(text, "reason ");
    core_buf_put_u64(text, reason);
}

bool booktool_voided(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    const bankbook_line_t *line;
    const ledger_record_t *entry;
    if (kind == RECON_LINE) {
        line = bankbook_line(run->book, ref);
        return line != NULL && line->void_reason != 0;
    }
    entry = kind == RECON_CASH && run->ledger != NULL ? ledger_entry(run->ledger, ref) : NULL;
    return entry != NULL && (entry->flags & LEDGER_FLAG_VOIDED) != 0;
}

bool booktool_settled(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    if (booktool_voided(run, kind, ref)) return true;
    if (run->recon == NULL) return false;
    if (kind == RECON_LINE) return recon_line_matched(run->recon, run->book, ref);
    return run->ledger != NULL && recon_cash_matched(run->recon, run->ledger, ref);
}

static void put_ids(core_buf_t *text, const uint32_t *matches, size_t count) {
    size_t position;
    booktool_put(text, "(match ");
    for (position = 0; position < count; position++) {
        if (position > 0) booktool_put(text, ", ");
        core_buf_put_u64(text, matches[position]);
    }
    core_buf_put_char(text, ')');
}

static uint32_t first_unbalanced(const booktool_run_t *run, const uint32_t *matches, size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        const recon_match_t *match = recon_match(run->recon, matches[position]);
        if (match != NULL && (match->flags & RECON_MATCH_BALANCED) == 0) return matches[position];
    }
    return 0;
}

static int64_t allocated_of(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    return kind == RECON_LINE ? recon_line_allocated(run->recon, ref) : recon_cash_allocated(run->recon, ref);
}

static int64_t amount_of(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    return kind == RECON_LINE ? booktool_line_euro(run, ref) : booktool_cash_signed(run, ref);
}

static void put_partly(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref, size_t count) {
    booktool_put(text, "partly matched ");
    booktool_put_amount(text, booktool_magnitude(allocated_of(run, kind, ref)));
    booktool_put(text, " of ");
    booktool_put_euro(text, booktool_magnitude(amount_of(run, kind, ref)));
    core_buf_put_char(text, ' ');
    put_ids(text, run->ctx->matches, count);
}

static void put_held_state(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref, size_t count) {
    uint32_t unbalanced = first_unbalanced(run, run->ctx->matches, count);
    if (booktool_settled(run, kind, ref)) {
        booktool_put(text, count == 1 && booktool_in_transit(run, run->ctx->matches[0]) ? "in transit " : "matched ");
        put_ids(text, run->ctx->matches, count);
    } else if (unbalanced != 0) {
        booktool_put(text, "in unbalanced match ");
        core_buf_put_u64(text, unbalanced);
    } else {
        put_partly(text, run, kind, ref, count);
    }
}

static void put_state(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    size_t count;
    if (run->recon == NULL) {
        booktool_put(text, "match state not available");
        return;
    }
    count = recon_matches_of(run->recon, kind, ref, run->ctx->matches, RECON_SUBJECT_MATCHES_MAX);
    if (count == 0) {
        booktool_put(text, "unmatched");
        return;
    }
    put_held_state(text, run, kind, ref, count);
}

static void put_line_state(core_buf_t *text, const booktool_run_t *run, const bankbook_line_t *line) {
    booktool_put(text, " | ");
    if (line->void_reason == 0) {
        put_state(text, run, RECON_LINE, line->line);
        return;
    }
    booktool_put(text, "voided (");
    put_void_word(text, line->void_reason);
    core_buf_put_char(text, ')');
}

static void put_aggregate(core_buf_t *text, const bankbook_line_t *line) {
    if ((line->flags & BANKBOOK_LINE_AGGREGATE) == 0) return;
    booktool_put(text, " | sum of ");
    core_buf_put_u64(text, line->rows);
    booktool_put(text, " rows");
    if (line->value_day == 0) return;
    booktool_put(text, " | night ");
    booktool_put_date(text, line->value_day);
}

void booktool_put_bank_line(core_buf_t *text, const booktool_run_t *run, uint32_t line) {
    const bankbook_line_t *held = bankbook_line(run->book, line);
    const bankbook_account_t *account = held == NULL ? NULL : bankbook_account(run->book, held->account);
    if (held == NULL) return;
    booktool_put(text, "Line ");
    core_buf_put_u64(text, line);
    booktool_put(text, " | ");
    booktool_put_date(text, held->booked_day);
    booktool_put(text, " | ");
    booktool_put_label(text, run->book, held->account);
    booktool_put(text, " | ");
    booktool_put_money(text, held->amount_cents, account == NULL ? BOOKTOOL_CURRENCY_EUR : account->currency);
    booktool_put(text, " | ");
    core_buf_put_str(text, bankbook_kind_name(held->kind));
    put_text_part(text, bankbook_text(run->book, line, BANKBOOK_TEXT_NAME));
    put_text_part(text, bankbook_text(run->book, line, BANKBOOK_TEXT_REFERENCE));
    put_text_part(text, bankbook_text(run->book, line, BANKBOOK_TEXT_PARTY_ACCOUNT));
    put_line_state(text, run, held);
    put_aggregate(text, held);
    core_buf_put_char(text, '\n');
}

static void put_counterparty(core_buf_t *text, const booktool_run_t *run, uint32_t entry) {
    core_str_t counterparty = {NULL, 0};
    if (run->ledger_texts != NULL) counterparty = ledger_counterparty(run->ledger_texts, entry);
    if (counterparty.len == 0) {
        booktool_put(text, "(none)");
        return;
    }
    core_buf_put_str(text, counterparty);
}

void booktool_put_cash_line(core_buf_t *text, const booktool_run_t *run, uint32_t entry) {
    const ledger_record_t *record = run->ledger == NULL ? NULL : ledger_entry(run->ledger, entry);
    if (record == NULL) return;
    booktool_put(text, "Cash ");
    core_buf_put_u64(text, entry);
    booktool_put(text, " | night ");
    booktool_put_date(text, record->night);
    booktool_put(text, record->direction == LEDGER_IN ? " | in " : " | out ");
    booktool_put_euro(text, record->amount_cents);
    booktool_put(text, " | ");
    core_buf_put_str(text, ledger_category_name(record->category));
    booktool_put(text, " | ");
    put_counterparty(text, run, entry);
    booktool_put(text, " | ");
    if ((record->flags & LEDGER_FLAG_VOIDED) != 0) {
        booktool_put(text, "voided");
    } else {
        put_state(text, run, RECON_CASH, entry);
    }
    core_buf_put_char(text, '\n');
}

void booktool_put_money_line(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    if (kind == RECON_LINE) booktool_put_bank_line(text, run, ref);
    if (kind == RECON_CASH) booktool_put_cash_line(text, run, ref);
}

static void put_invoice_text(core_buf_t *text, const booktool_run_t *run, uint32_t invoice, uint8_t field,
                             const char *missing) {
    core_str_t value = {NULL, 0};
    if (run->invoice_texts != NULL) value = invoices_text(run->invoice_texts, invoice, field);
    if (value.len == 0) {
        booktool_put(text, missing);
        return;
    }
    core_buf_put_str(text, value);
}

void booktool_put_invoice_line(core_buf_t *text, const booktool_run_t *run, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    int64_t open = invoices_gross_cents(run->invoices, invoice) - recon_invoice_allocated(run->recon, invoice);
    booktool_put(text, "Invoice ");
    core_buf_put_u64(text, invoice);
    booktool_put(text, " | ");
    put_invoice_text(text, run, invoice, INVOICES_FIELD_SUPPLIER, "(supplier not read)");
    booktool_put(text, " | ");
    put_invoice_text(text, run, invoice, INVOICES_FIELD_NUMBER, "none");
    booktool_put(text, " | ");
    if (record == NULL || record->gross_cents == 0) {
        booktool_put(text, "gross not read");
    } else {
        booktool_put_money(text, record->gross_cents, record->currency);
    }
    booktool_put(text, " | now ");
    booktool_put_euro(text, open);
    booktool_put_line(text, " open");
}

void booktool_put_request_line(core_buf_t *text, const booktool_run_t *run, uint32_t request) {
    const payreq_record_t *record = run->requests == NULL ? NULL : payreq_get(run->requests, request);
    payreq_status_t status = run->requests == NULL ? PAYREQ_UNKNOWN : payreq_status(run->requests, request, NULL);
    booktool_put(text, "Request ");
    core_buf_put_u64(text, request);
    booktool_put(text, " | ");
    booktool_put_euro(text, record == NULL ? 0 : record->amount_cents);
    booktool_put(text, " | ");
    booktool_put_line(text, request_words[status <= PAYREQ_CANCELLED ? status : PAYREQ_UNKNOWN]);
}

void booktool_put_person(core_buf_t *text, const booktool_run_t *run, uint32_t person) {
    core_str_t name = {NULL, 0};
    if (person == 0) {
        booktool_put(text, "nobody");
        return;
    }
    if (run->people != NULL) name = people_name(run->people, person);
    if (name.len > 0) {
        core_buf_put_str(text, name);
        return;
    }
    booktool_put(text, "person ");
    core_buf_put_u64(text, person);
}

static void put_why_words(core_buf_t *text, const booktool_run_t *run, const booktool_why_t *why) {
    core_buf_put_str(text, recon_reason_name(why->reason));
    if (why->undocumented != 0) {
        core_buf_put_char(text, ' ');
        core_buf_put_str(text, recon_undocumented_name(why->undocumented));
    }
    if (why->night != 0) {
        booktool_put(text, " night ");
        booktool_put_date(text, why->night);
    }
    if (why->payee == 0) return;
    booktool_put(text, " payee ");
    booktool_put_person(text, run, why->payee);
}

void booktool_put_why(core_buf_t *text, const booktool_run_t *run, const booktool_why_t *why) {
    booktool_put(text, "reason ");
    put_why_words(text, run, why);
}

void booktool_put_reason_line(core_buf_t *text, const booktool_run_t *run, const recon_member_rec_t *member) {
    booktool_why_t why = {member->reason, member->undocumented, member->night, member->payee, {NULL, 0}};
    booktool_put(text, "Reason ");
    put_why_words(text, run, &why);
    core_buf_put_char(text, ' ');
    booktool_put_euro(text, member->amount_cents);
    core_buf_put_char(text, '\n');
}

void booktool_put_signed_money(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    const bankbook_line_t *line = kind == RECON_LINE ? bankbook_line(run->book, ref) : NULL;
    const bankbook_account_t *account = line == NULL ? NULL : bankbook_account(run->book, line->account);
    if (line == NULL) {
        booktool_put_euro(text, booktool_cash_signed(run, ref));
        return;
    }
    booktool_put_money(text, line->amount_cents, account == NULL ? BOOKTOOL_CURRENCY_EUR : account->currency);
}
