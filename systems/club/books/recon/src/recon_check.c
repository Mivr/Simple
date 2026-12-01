#include "systems/club/books/recon/src/recon_internal.h"

enum { ASCII_SPACE = 0x20, ASCII_DELETE = 0x7F };

static bool note_allowed(uint8_t reason) {
    return reason == RECON_REASON_OWNER || reason == RECON_REASON_OWN_TRANSFER || reason == RECON_REASON_REFUND ||
           reason == RECON_REASON_UNDOCUMENTED;
}

static bool note_ok(const recon_member_t *member) {
    if (member->note_len > RECON_NOTE_MAX) return false;
    if (member->reason == RECON_REASON_OTHER) return member->note_len >= 1;
    return member->note_len == 0 || note_allowed(member->reason);
}

static bool shift_pay(const recon_member_t *member) {
    return member->reason == RECON_REASON_UNDOCUMENTED && member->undocumented == RECON_UNDOCUMENTED_SHIFT_PAY;
}

static bool night_ok(const recon_member_t *member) {
    if (member->reason == RECON_REASON_CARD_INCOME || shift_pay(member)) return recon_day_ok(member->night);
    if (member->reason == RECON_REASON_SALARY) return member->night == 0 || recon_day_ok(member->night);
    return member->night == 0;
}

static bool payee_ok(const recon_member_t *member) {
    if (shift_pay(member)) return member->payee != 0;
    return member->payee == 0 || member->reason == RECON_REASON_SALARY;
}

static bool undocumented_ok(const recon_member_t *member) {
    if (member->reason != RECON_REASON_UNDOCUMENTED) return member->undocumented == 0;
    return member->undocumented >= RECON_UNDOCUMENTED_SHIFT_PAY && member->undocumented <= RECON_UNDOCUMENTED_OTHER;
}

static bool reason_fields_ok(const recon_member_t *member) {
    if (member->reason < RECON_REASON_FEE || member->reason > RECON_REASON_COUNT_DIFFERENCE) return false;
    if (member->ref != 0 || !undocumented_ok(member) || !note_ok(member)) return false;
    return night_ok(member) && payee_ok(member);
}

static bool subject_fields_ok(const recon_member_t *member) {
    if (member->reason != 0 || member->undocumented != 0 || member->note_len != 0) return false;
    if (member->night != 0 || member->payee != 0 || member->ref == 0) return false;
    return member->amount_cents != 0 || member->kind == RECON_REQUEST;
}

static bool amount_ok(int64_t amount) {
    return amount <= RECON_AMOUNT_MAX_CENTS && amount >= -RECON_AMOUNT_MAX_CENTS;
}

uint8_t recon_member_problem(const recon_member_t *member) {
    if (member->kind < RECON_LINE || member->kind > RECON_REASON) return RECON_REJECT_BAD_FIELD;
    if (member->person == 0 || member->decided_utc <= 0) return RECON_REJECT_BAD_FIELD;
    if (!recon_all_zero(member->reserved, sizeof member->reserved)) return RECON_REJECT_BAD_FIELD;
    if (!amount_ok(member->amount_cents)) return RECON_REJECT_BAD_FIELD;
    if (member->kind == RECON_REASON) {
        if (member->amount_cents == 0 || !reason_fields_ok(member)) return RECON_REJECT_BAD_FIELD;
        return RECON_VALID;
    }
    return subject_fields_ok(member) ? RECON_VALID : RECON_REJECT_BAD_FIELD;
}

uint8_t recon_dissolve_problem(const recon_dissolve_t *decision) {
    if (decision->person == 0 || decision->decided_utc <= 0) return RECON_REJECT_BAD_FIELD;
    if (decision->reason_len == 0 || decision->reason_len > RECON_NOTE_MAX) return RECON_REJECT_BAD_FIELD;
    return recon_all_zero(decision->reserved, sizeof decision->reserved) ? RECON_VALID : RECON_REJECT_BAD_FIELD;
}

static bool no_control_byte(const char *text, size_t length) {
    size_t position;
    for (position = 0; position < length; position++) {
        unsigned char byte = (unsigned char)text[position];
        if (byte < ASCII_SPACE || byte == ASCII_DELETE) return false;
    }
    return true;
}

bool recon_part_fields_ok(const textparts_part_t *part) {
    if (!textparts_part_ok(part)) return false;
    if (part->field < RECON_TEXT_NOTE || part->field > RECON_TEXT_DISSOLVE) return false;
    return no_control_byte(part->text, part->len);
}
