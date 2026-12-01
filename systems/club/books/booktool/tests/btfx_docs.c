#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum { NOON_S = 43200, DECIDED_UTC = 1700000000, CONFIDENCE = 90, VAT_SHARE = 6 };

static bool send_parts(uint16_t command, uint16_t fact, uint32_t owner, uint8_t field, const char *text) {
    core_str_t whole = core_str_from_cstr(text);
    size_t parts = textparts_count(whole), part;
    for (part = 0; part < parts; part++) {
        textparts_part_t piece;
        if (!textparts_make(whole, part, &piece)) return false;
        club_id_from_u32(piece.owner, owner);
        piece.field = field;
        if (!btfx_command(command, &piece, sizeof piece, fact)) return false;
    }
    return true;
}

static uint8_t length_of(const char *text) {
    return text == NULL ? 0 : (uint8_t)strlen(text);
}

static bool line_texts(uint32_t line, const char *name, const char *reference, const char *party) {
    if (name != NULL && !send_parts(BANKBOOK_PUT_TEXT, BANKBOOK_TEXT_SET, line, BANKBOOK_TEXT_NAME, name)) return false;
    if (reference != NULL &&
        !send_parts(BANKBOOK_PUT_TEXT, BANKBOOK_TEXT_SET, line, BANKBOOK_TEXT_REFERENCE, reference)) {
        return false;
    }
    return party == NULL || send_parts(BANKBOOK_PUT_TEXT, BANKBOOK_TEXT_SET, line, BANKBOOK_TEXT_PARTY_ACCOUNT, party);
}

static bankbook_line_t line_of(uint16_t statement, int32_t booked_day, int64_t amount_cents, uint8_t kind,
                               uint32_t seed) {
    const bankbook_statement_t *held = bankbook_statement(btfx_book(), statement);
    bankbook_line_t line;
    memset(&line, 0, sizeof line);
    line.statement = statement;
    line.account = held == NULL ? 0 : held->account;
    line.kind = kind;
    line.booked_day = booked_day;
    line.amount_cents = amount_cents;
    line.balance_cents = BANKBOOK_NO_BALANCE;
    btfx_ref(seed, line.bank_ref);
    line.rows = 1;
    line.seq = (uint16_t)(seed % 65535u + 1u);
    return line;
}

uint32_t btfx_bank_line(uint16_t statement, const char *booked, int64_t amount_cents, uint8_t kind, uint32_t seed,
                        const char *name, const char *reference, const char *party) {
    bankbook_line_t line = line_of(statement, btfx_day(booked), amount_cents, kind, seed);
    uint32_t made;
    line.name_len = length_of(name);
    line.reference_len = length_of(reference);
    line.party_account_len = length_of(party);
    if (!btfx_command(BANKBOOK_PUT_LINE, &line, sizeof line, BANKBOOK_LINE_SET)) return 0;
    made = btfx_book()->n_lines;
    return line_texts(made, name, reference, party) ? made : 0;
}

uint32_t btfx_card_night(uint16_t statement, const char *booked, int64_t amount_cents, const char *night,
                         uint32_t seed) {
    bankbook_line_t line = line_of(statement, btfx_day(booked), amount_cents, BANKBOOK_KIND_CARD_SETTLEMENT, seed);
    line.flags = BANKBOOK_LINE_AGGREGATE;
    line.rows = 12;
    line.value_day = btfx_day(night);
    if (!btfx_command(BANKBOOK_PUT_LINE, &line, sizeof line, BANKBOOK_LINE_SET)) return 0;
    return btfx_book()->n_lines;
}

bool btfx_void_line(uint32_t line, uint8_t reason) {
    bankbook_void_t decision;
    memset(&decision, 0, sizeof decision);
    decision.id = line;
    decision.what = BANKBOOK_VOID_LINE;
    decision.reason = reason;
    decision.person = BTFX_ANA;
    decision.decided_utc = DECIDED_UTC;
    return btfx_command(BANKBOOK_VOID, &decision, sizeof decision, BANKBOOK_VOIDED);
}

uint32_t btfx_matches(void) {
    const recon_slice_t *recon = btfx_slice(RECON_SLICE);
    return recon == NULL ? 0 : recon->n_matches;
}

uint32_t btfx_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount_cents) {
    recon_member_t member;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = kind;
    member.ref = kind == RECON_REASON ? 0 : ref;
    member.reason = kind == RECON_REASON ? (uint8_t)ref : 0;
    member.person = BTFX_ANA;
    member.amount_cents = amount_cents;
    member.decided_utc = DECIDED_UTC;
    if (!btfx_command(RECON_ADD_MEMBER, &member, sizeof member, RECON_MEMBER_ADDED)) return 0;
    return match == 0 ? btfx_matches() : match;
}

uint32_t btfx_settle(uint32_t line, uint8_t reason) {
    int64_t euro = 0;
    uint32_t match;
    if (!bankbook_line_euro(btfx_book(), line, &euro)) return 0;
    match = btfx_member(0, RECON_LINE, line, euro);
    if (match == 0 || btfx_member(match, RECON_REASON, reason, -euro) == 0) return 0;
    return match;
}

uint32_t btfx_cash(const char *night, int32_t cents, uint8_t direction, uint8_t kind, uint8_t category,
                   const char *counterparty) {
    const ledger_slice_t *ledger = btfx_slice(LEDGER_SLICE);
    ledger_entry_t entry;
    size_t length = counterparty == NULL ? 0 : strlen(counterparty);
    memset(&entry, 0, sizeof entry);
    entry.entry = ledger->n_entries + 1u;
    entry.night = btfx_day(night);
    entry.amount_cents = cents;
    entry.recorded_by = BTFX_BORIS;
    entry.recorded_utc = DECIDED_UTC;
    entry.direction = direction;
    entry.kind = kind;
    entry.category = category;
    memcpy(entry.counterparty, counterparty == NULL ? "" : counterparty,
           length < LEDGER_COUNTERPARTY_MAX ? length : LEDGER_COUNTERPARTY_MAX);
    if (!btfx_replay(LEDGER_ENTRY_ADDED, &entry, sizeof entry) || ledger->n_entries != entry.entry) return 0;
    return entry.entry;
}

bool btfx_void_cash(uint32_t entry) {
    const ledger_slice_t *ledger = btfx_slice(LEDGER_SLICE);
    ledger_void_t voiding;
    memset(&voiding, 0, sizeof voiding);
    voiding.entry = entry;
    voiding.voided_by = BTFX_BORIS;
    voiding.voided_utc = DECIDED_UTC;
    voiding.number = (uint16_t)(ledger->n_voids + 1u);
    voiding.reason_len = 5;
    memcpy(voiding.reason, "wrong", 5);
    return btfx_replay(LEDGER_ENTRY_VOIDED, &voiding, sizeof voiding);
}

static invoices_reading_t reading_of(uint32_t invoice, int32_t gross_cents, uint16_t currency, uint8_t kind) {
    invoices_reading_t reading;
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice;
    reading.issued_day = btfx_day("2026-11-10") + (int32_t)(invoice % 7u);
    reading.tax_day = reading.issued_day;
    reading.due_day = reading.issued_day + 14;
    reading.vat_cents = gross_cents / VAT_SHARE;
    reading.net_cents = gross_cents - reading.vat_cents;
    reading.gross_cents = gross_cents;
    reading.currency = currency;
    reading.outcome = INVOICES_READ;
    reading.kind = kind;
    reading.method = INVOICES_METHOD_BANK;
    memset(reading.confidence, CONFIDENCE, sizeof reading.confidence);
    return reading;
}

uint32_t btfx_invoice(int32_t gross_cents, uint16_t currency, uint8_t kind, const char *supplier, const char *number,
                      const char *iban) {
    const invoices_slice_t *invoices = btfx_slice(INVOICES_SLICE);
    uint32_t made = btfx_files(invoices->n_records + 1u);
    invoices_reading_t reading = reading_of(made, gross_cents, currency, kind);
    reading.supplier_len = length_of(supplier);
    reading.number_len = length_of(number);
    reading.codes = iban == NULL ? 0 : (uint16_t)(1u << (INVOICES_FIELD_IBAN - 1u));
    if (!btfx_command(INVOICES_PUT_READING, &reading, sizeof reading, INVOICES_READING_SET)) return 0;
    if (supplier != NULL &&
        !send_parts(INVOICES_PUT_TEXT, INVOICES_TEXT_SET, made, INVOICES_FIELD_SUPPLIER, supplier)) {
        return 0;
    }
    if (number != NULL && !send_parts(INVOICES_PUT_TEXT, INVOICES_TEXT_SET, made, INVOICES_FIELD_NUMBER, number)) {
        return 0;
    }
    if (iban != NULL && !send_parts(INVOICES_PUT_TEXT, INVOICES_TEXT_SET, made, INVOICES_FIELD_IBAN, iban)) return 0;
    return made;
}

bool btfx_link(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    invoices_payment_t payment;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.reference = reference;
    payment.person = BTFX_BORIS;
    payment.paid_by = paid_by;
    payment.decided_utc = DECIDED_UTC;
    return btfx_command(INVOICES_SET_PAYMENT, &payment, sizeof payment, INVOICES_PAYMENT_SET);
}

uint32_t btfx_request(int32_t cents, const char *iban, const char *requested) {
    const payreq_slice_t *requests = btfx_slice(PAYREQ_SLICE);
    payreq_request_t request;
    memset(&request, 0, sizeof request);
    request.request = requests->n_requests + 1u;
    request.requested_by = BTFX_BORIS;
    request.requested_utc = eutime_local_to_utc(btfx_day(requested), NOON_S, CLUB_UTC_OFFSET_S);
    request.amount_cents = cents;
    request.due_day = btfx_day(requested) + 7;
    request.reason_len = 4;
    request.iban_len = length_of(iban);
    memcpy(request.iban, iban, request.iban_len);
    if (!btfx_replay(PAYREQ_ADDED, &request, sizeof request) || requests->n_requests != request.request) return 0;
    return request.request;
}

bool btfx_cancel_request(uint32_t request) {
    payreq_cancel_t cancel;
    memset(&cancel, 0, sizeof cancel);
    cancel.request = request;
    cancel.cancelled_by = BTFX_BORIS;
    cancel.cancelled_utc = DECIDED_UTC;
    return btfx_replay(PAYREQ_CANCEL_RECORDED, &cancel, sizeof cancel);
}

bool btfx_match_world(void) {
    if (!btfx_open(btfx_local("2026-12-10", 10, 0))) return false;
    if (btfx_account("bank-main", BANKBOOK_ACCOUNT_BANK, BTFX_EUR, "BG51EXMP96611020345678", "2025-01-01") != 1) {
        return false;
    }
    if (btfx_account("wallet-eur", BANKBOOK_ACCOUNT_ACQUIRER_WALLET, BTFX_EUR, NULL, "2025-01-01") != 2) return false;
    if (btfx_account("bank-leva", BANKBOOK_ACCOUNT_BANK, BTFX_BGN, NULL, "2025-01-01") != 3) return false;
    return btfx_statement(1, "2026-09-01", "2026-12-31", 0, 0, 0) == 1 &&
           btfx_statement(2, "2026-09-01", "2026-12-31", 0, 0, 0) == 2 &&
           btfx_statement(3, "2026-09-01", "2026-12-31", 0, 0, 0) == 3;
}
