#include "systems/money/books/recon/src/recon_part.h"

static bool note_allowed(uint8_t reason) {
    return reason == BOOKS_REASON_OWNER || reason == BOOKS_REASON_OWN_TRANSFER || reason == BOOKS_REASON_REFUND ||
           reason == BOOKS_REASON_UNDOCUMENTED;
}

static bool note_ok(const books_recon_member_added *member) {
    if (member->note_len > RECON_NOTE_MAX) return false;
    if (member->reason == BOOKS_REASON_OTHER) return member->note_len >= 1;
    return member->note_len == 0 || note_allowed(member->reason);
}

static bool shift_pay(const books_recon_member_added *member) {
    return member->reason == BOOKS_REASON_UNDOCUMENTED && member->undocumented == BOOKS_UNDOCUMENTED_SHIFT_PAY;
}

static bool night_ok(const books_recon_member_added *member) {
    if (member->reason == BOOKS_REASON_CARD_INCOME || shift_pay(member)) return recon_day_ok(member->night);
    if (member->reason == BOOKS_REASON_SALARY) return member->night == 0 || recon_day_ok(member->night);
    return member->night == 0;
}

static bool payee_ok(const books_recon_member_added *member) {
    if (shift_pay(member)) return member->payee != 0;
    return member->payee == 0 || member->reason == BOOKS_REASON_SALARY;
}

static bool undocumented_ok(const books_recon_member_added *member) {
    if (member->reason != BOOKS_REASON_UNDOCUMENTED) return member->undocumented == 0;
    return member->undocumented >= BOOKS_UNDOCUMENTED_SHIFT_PAY && member->undocumented <= BOOKS_UNDOCUMENTED_OTHER;
}

static bool reason_fields_ok(const books_recon_member_added *member) {
    if (member->reason < BOOKS_REASON_FEE || member->reason > BOOKS_REASON_COUNT_DIFFERENCE) return false;
    if (member->ref != 0 || !undocumented_ok(member) || !note_ok(member)) return false;
    return night_ok(member) && payee_ok(member);
}

static bool subject_fields_ok(const books_recon_member_added *member) {
    if (member->reason != 0 || member->undocumented != 0 || member->note_len != 0) return false;
    if (member->night != 0 || member->payee != 0 || member->ref == 0) return false;
    return member->amount_cents != 0 || member->kind == BOOKS_MEMBER_REQUEST;
}

static bool amount_ok(int64_t amount) {
    return amount <= RECON_AMOUNT_MAX_CENTS && amount >= -RECON_AMOUNT_MAX_CENTS;
}

static bool text_ok(core_str_t text, uint8_t length) {
    return text.len == length && recon_printable(text);
}

static bool header_ok(const recon_candidate *candidate) {
    const books_recon_member_added *member = &candidate->member;
    if (member->kind < BOOKS_MEMBER_LINE || member->kind > BOOKS_MEMBER_REASON) return false;
    if (member->person == 0 || candidate->seconds <= 0) return false;
    if (!recon_all_zero(member->reserved, sizeof member->reserved) || member->text_missing != 0) return false;
    return amount_ok(member->amount_cents) && text_ok(candidate->note, member->note_len);
}

uint8_t recon_member_fields(const recon_candidate *candidate) {
    const books_recon_member_added *member = &candidate->member;
    if (!header_ok(candidate)) return BOOKS_RECON_REJECT_BAD_FIELD;
    if (member->kind == BOOKS_MEMBER_REASON) {
        return member->amount_cents != 0 && reason_fields_ok(member) ? RECON_VALID : BOOKS_RECON_REJECT_BAD_FIELD;
    }
    return subject_fields_ok(member) ? RECON_VALID : BOOKS_RECON_REJECT_BAD_FIELD;
}

uint8_t recon_dissolve_fields(const recon_dissolving *dissolving) {
    const books_recon_dissolved *fact = &dissolving->dissolved;
    if (fact->person == 0 || dissolving->seconds <= 0) return BOOKS_RECON_REJECT_BAD_FIELD;
    if (fact->reason_len == 0 || fact->reason_len > RECON_NOTE_MAX) return BOOKS_RECON_REJECT_BAD_FIELD;
    if (fact->text_missing != 0 || !text_ok(dissolving->reason, fact->reason_len)) return BOOKS_RECON_REJECT_BAD_FIELD;
    return recon_all_zero(fact->reserved, sizeof fact->reserved) ? RECON_VALID : BOOKS_RECON_REJECT_BAD_FIELD;
}
