#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

enum { FOLD_BYTES = 512, MICROSECONDS = 1000000 };

const char rqb_ice_id[] = "3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d";
const char rqb_sound_id[] = "9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f";
const char rqb_ice_iban[] = "BG95EXMP12341012345678";
const char rqb_sound_iban[] = "BG73TEST56781098765432";
const char rqb_other_iban[] = "BG15XMPL98765432109876";

static const ev_fold *fold_of(const ev_selector *selector, uint16_t kind) {
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static bool fold_bytes(const ev_selector *selector, void *state, uint16_t kind, const void *fixed) {
    const ev_fold *fold = fold_of(selector, kind);
    ev_head head = {.len = fold == NULL ? 0u : fold->least, .kind = kind, .seq = 1, .time_us = rqb_now() * MICROSECONDS};
    if (fold == NULL) return false;
    fold->fold(state, &head, fixed);
    return true;
}

typedef struct fold_target {
    const ev_selector *selector;
    void *state;
} fold_target;

static bool fold_with_tail(const fold_target *target, uint16_t kind, const void *fixed, const char *tail) {
    static _Alignas(8) unsigned char payload[FOLD_BYTES];
    const ev_fold *fold = fold_of(target->selector, kind);
    size_t length = strlen(tail);
    ev_head head = {.len = fold == NULL ? 0u : fold->least + (uint32_t)length, .kind = kind, .seq = 1,
                    .time_us = rqb_now() * MICROSECONDS};
    if (fold == NULL || head.len > sizeof payload) return false;
    memcpy(payload, fixed, fold->least);
    memcpy(payload + fold->least, tail, length);
    fold->fold(target->state, &head, payload);
    return true;
}

bool rqb_person(uint32_t number, const char *name) {
    money_venue_person *person;
    if (number == 0u || number > PEOPLE_CAP || strlen(name) >= sizeof person->name) return false;
    person = &rqb_venue()->people.person[number - 1u];
    memset(person, 0, sizeof *person);
    person->number = number;
    person->active = 1;
    memcpy(person->name, name, strlen(name));
    if (rqb_venue()->people.n_people < number) rqb_venue()->people.n_people = number;
    return true;
}

static bool payee_named(const char *account, uint8_t field, const char *text) {
    bank_wallet_name name;
    memset(&name, 0, sizeof name);
    if (!wallet_id_from_text(core_str_from_cstr(account), name.account) || strlen(text) > BANK_NAME_MAX) return false;
    name.field = field;
    name.len = (uint8_t)strlen(text);
    memcpy(name.text, text, name.len);
    return fold_bytes(&wallet_module.selectors[0], rqb_wallet(), BANK_WALLET_BENEFICIARY_NAMED, &name);
}

bool rqb_payee_flagged(const char *account, const char *iban, uint8_t flags) {
    bank_wallet_beneficiary payee;
    memset(&payee, 0, sizeof payee);
    if (!wallet_id_from_text(core_str_from_cstr(account), payee.account)) return false;
    payee.iban_len = (uint8_t)strlen(iban);
    memcpy(payee.iban, iban, payee.iban_len);
    payee.flags = flags;
    payee.currency = EURO_CURRENCY_EUR;
    return fold_bytes(&wallet_module.selectors[0], rqb_wallet(), BANK_WALLET_BENEFICIARY_SET, &payee);
}

bool rqb_payee(const char *account, const char *iban, const char *friendly, const char *name) {
    if (!rqb_payee_flagged(account, iban, 0)) return false;
    return payee_named(account, BANK_NAME_FRIENDLY, friendly) && payee_named(account, BANK_NAME_BENEFICIARY, name);
}

bool rqb_add(const rqb_new *made) {
    bank_payreq_added added;
    memset(&added, 0, sizeof added);
    added.request = money_bank_request_count(rqb_bank()) + 1u;
    added.requested_by = made->person;
    added.amount_cents = made->cents;
    added.due_day = rqb_day(made->due);
    added.reason_len = (uint16_t)strlen(made->reason);
    added.iban_len = (uint8_t)strlen(made->iban);
    memcpy(added.iban, made->iban, added.iban_len);
    fold_target target = {&money_bank_module.selectors[0], rqb_bank()};
    return fold_with_tail(&target, BANK_PAYREQ_ADDED, &added, made->reason);
}

bool rqb_request(uint32_t person, const char *iban, int32_t cents, const char *due) {
    rqb_new made = {.person = person, .iban = iban, .due = due, .reason = "Ice for Friday", .cents = cents};
    return rqb_add(&made);
}

bool rqb_mark(uint32_t request, uint32_t person, const char *paid) {
    bank_payreq_payment_marked marked;
    memset(&marked, 0, sizeof marked);
    marked.request = request;
    marked.marked_by = person;
    marked.paid_day = rqb_day(paid);
    marked.paid_by = BANK_PAID_BY_PERSON;
    return fold_bytes(&money_bank_module.selectors[0], rqb_bank(), BANK_PAYREQ_PAYMENT_MARKED, &marked);
}

bool rqb_cancel(uint32_t request, uint32_t person) {
    bank_payreq_cancel_recorded cancelled = {.request = request, .cancelled_by = person};
    return fold_bytes(&money_bank_module.selectors[0], rqb_bank(), BANK_PAYREQ_CANCEL_RECORDED, &cancelled);
}

bool rqb_reason_set(uint32_t request, const char *text) {
    bank_payreq_reason_set set = {.request = request, .text_bytes = (uint16_t)strlen(text)};
    fold_target target = {&payreq_module.selectors[1], rqb_reasons()};
    return fold_with_tail(&target, BANK_PAYREQ_REASON_SET, &set, text);
}

uint32_t rqb_invoice(int32_t gross_cents, uint8_t kind) {
    money_invoices_slice *slice = rqb_invoices();
    uint32_t invoice = slice->n_records + 1u;
    if (invoice > MONEY_INVOICES_CAP) return 0;
    slice->records[invoice - 1u] = (money_invoices_record){.gross_cents = gross_cents, .currency = MONEY_INVOICES_CURRENCY_EUR,
                                                           .kind = kind, .reader_state = INVOICES_READ};
    slice->n_records = invoice;
    return invoice;
}

bool rqb_link(uint32_t invoice, uint32_t request) {
    money_invoices_slice *slice = rqb_invoices();
    if (invoice == 0u || invoice > slice->n_records) return false;
    slice->records[invoice - 1u].paid_by = INVOICES_PAID_BY_REQUEST;
    slice->records[invoice - 1u].paid_ref = request;
    return true;
}

bool rqb_story_two(void) {
    if (!rqb_open() || !rqb_person(RQB_ANA, "Ana Petrova") || !rqb_person(RQB_BORIS, "Boris Kolev")) return false;
    if (!rqb_payee(rqb_ice_id, rqb_ice_iban, "Ice supplier", "Example Ice Ltd")) return false;
    rqb_set_now(rqb_local("2026-11-30", 14, 30));
    if (!rqb_request(RQB_ANA, rqb_ice_iban, 4000, "2026-12-03") || !rqb_request(RQB_ANA, rqb_ice_iban, 4000, "2026-12-03")) {
        return false;
    }
    rqb_set_now(rqb_local("2026-11-30", 15, 0));
    return true;
}
