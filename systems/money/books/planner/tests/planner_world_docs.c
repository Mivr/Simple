#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/planner/tests/planner_world.h"

enum { SCENE_NOON_S = 43200, SCENE_SEEN_S = 1790000000 };

static bool scene_put_number(money_invoices_record *record, const char *number) {
    money_invoices_slice *slice = scene_invoices();
    size_t bytes = number == NULL ? 0 : strlen(number);
    money_invoices_text *ref = &record->text[MONEY_INVOICES_SLOT_NUMBER];
    if (bytes == 0) return true;
    if (bytes > UINT16_MAX || slice->text_used + bytes > MONEY_INVOICES_POOL_BYTES) return false;
    memcpy(slice->pool + slice->text_used, number, bytes);
    ref->offset = slice->text_used;
    ref->length = (uint16_t)bytes;
    ref->capacity = (uint16_t)bytes;
    slice->text_used += (uint32_t)bytes;
    return true;
}

static bool scene_put_iban(money_invoices_record *record, const char *iban) {
    money_invoices_slice *slice = scene_invoices();
    size_t bytes = iban == NULL ? 0 : strlen(iban);
    money_invoices_iban *entry;
    if (bytes == 0) return true;
    if (bytes > INVOICES_IBAN_MAX || slice->n_ibans >= MONEY_INVOICES_IBANS_CAP) return false;
    entry = &slice->ibans[slice->n_ibans++];
    memcpy(entry->iban, iban, bytes);
    entry->length = (uint8_t)bytes;
    record->iban = (uint16_t)slice->n_ibans;
    return true;
}

uint32_t scene_invoice(int32_t gross_cents, uint8_t kind, const char *number, const char *iban) {
    money_invoices_slice *slice = scene_invoices();
    money_invoices_record *record;
    if (slice->n_records >= MONEY_INVOICES_CAP) return 0;
    record = &slice->records[slice->n_records++];
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_READ;
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->kind = kind;
    record->gross_cents = gross_cents;
    record->currency = SCENE_EUR;
    record->seen_utc = SCENE_SEEN_S;
    if (!scene_put_number(record, number) || !scene_put_iban(record, iban)) return 0;
    return slice->n_records;
}

bool scene_link(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    if (invoice == 0 || invoice > scene_invoices()->n_records || invoice > MONEY_INVOICES_CAP) return false;
    scene_invoices()->records[invoice - 1u].paid_by = paid_by;
    scene_invoices()->records[invoice - 1u].paid_ref = reference;
    return true;
}

uint32_t scene_request(int32_t cents, const char *iban, const char *requested_day) {
    money_bank_bank *held = scene_bank();
    money_bank_request *record;
    size_t bytes = iban == NULL ? 0 : strlen(iban);
    if (held->n_requests >= MONEY_BANK_REQUESTS_CAP || bytes > BANK_IBAN_MAX) return 0;
    record = &held->request[held->n_requests++];
    memset(record, 0, sizeof *record);
    record->request = held->n_requests;
    record->requested_by = SCENE_PERSON;
    record->requested_utc = eutime_local_to_utc(scene_day(requested_day), SCENE_NOON_S, MONEY_BANK_UTC_OFFSET_S);
    record->amount_cents = cents;
    record->status = MONEY_BANK_REQUESTED;
    record->iban_len = (uint8_t)bytes;
    if (bytes > 0) memcpy(record->iban, iban, bytes);
    return held->n_requests;
}

bool scene_request_status(uint32_t request, uint8_t status) {
    if (request == 0 || request > scene_bank()->n_requests || request > MONEY_BANK_REQUESTS_CAP) return false;
    scene_bank()->request[request - 1u].status = status;
    return true;
}

bool scene_close_month(const char *month_first) {
    books_monthend_closed closed;
    memset(&closed, 0, sizeof closed);
    closed.month_day = scene_day(month_first);
    closed.person = SCENE_PERSON;
    return closed.month_day != 0 && planner_scene_fold(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed);
}

bool scene_void(uint8_t what, uint32_t target, uint8_t reason) {
    books_bankbook_voided voided;
    memset(&voided, 0, sizeof voided);
    voided.target = target;
    voided.what = what;
    voided.reason = reason;
    voided.person = SCENE_PERSON;
    return planner_scene_fold(BOOKS_BANKBOOK_VOIDED, &voided, sizeof voided);
}

static bool scene_member_fold(uint32_t match, uint8_t kind, uint32_t ref, int64_t cents) {
    const books_bankbook_line_set *line = kind == BOOKS_MEMBER_LINE ? bankbook_line_of(scene_book(), ref) : NULL;
    books_recon_member_added member;
    memset(&member, 0, sizeof member);
    member.night = line != NULL ? line->booked_day : 0;
    member.match = match;
    member.kind = kind;
    member.ref = kind == BOOKS_MEMBER_REASON ? 0u : ref;
    member.reason = kind == BOOKS_MEMBER_REASON ? (uint8_t)ref : 0u;
    member.person = SCENE_PERSON;
    member.amount_cents = cents;
    return planner_scene_fold(BOOKS_RECON_MEMBER_ADDED, &member, sizeof member);
}

uint32_t scene_settle(uint32_t line, uint8_t reason) {
    const books_bankbook_line_set *held = bankbook_line_of(scene_book(), line);
    uint32_t match = scene_matches()->n_matches + 1u;
    int64_t euro = 0;
    if (held == NULL || !bankbook_line_euro(scene_book(), line, &euro)) return 0;
    if (!scene_member_fold(match, BOOKS_MEMBER_LINE, line, euro)) return 0;
    if (!scene_member_fold(match, BOOKS_MEMBER_REASON, reason, -euro)) return 0;
    return scene_matches()->n_matches == match ? match : 0;
}

static bool scene_fee_fold(uint32_t match, int32_t night) {
    books_recon_member_added member;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = BOOKS_MEMBER_REASON;
    member.reason = BOOKS_REASON_FEE;
    member.night = night;
    member.person = SCENE_PERSON;
    member.amount_cents = 1;
    return planner_scene_fold(BOOKS_RECON_MEMBER_ADDED, &member, sizeof member);
}

bool scene_hold(uint32_t line, uint32_t matches, uint32_t reasons) {
    for (uint32_t held = 0; held < matches; held++) {
        uint32_t match = scene_matches()->n_matches + 1u;
        if (!scene_member_fold(match, BOOKS_MEMBER_LINE, line, -(int64_t)reasons)) return false;
        for (uint32_t reason = 1; reason <= reasons; reason++) {
            if (!scene_fee_fold(match, (int32_t)reason)) return false;
        }
        if (scene_matches()->n_matches != match) return false;
    }
    return true;
}

bool scene_match_world(void) {
    scene_reset();
    if (scene_account("bank-main", BOOKS_ACCOUNT_BANK, SCENE_EUR) != 1) return false;
    if (scene_account("wallet-eur", BOOKS_ACCOUNT_ACQUIRER_WALLET, SCENE_EUR) != 2) return false;
    return scene_account("bank-leva", BOOKS_ACCOUNT_BANK, SCENE_BGN) == 3;
}
