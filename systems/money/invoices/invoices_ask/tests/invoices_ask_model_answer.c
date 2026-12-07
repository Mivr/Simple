#include <string.h>

#include "systems/money/invoices/invoices_ask/tests/invoices_ask_model.h"

enum {
    WORD_SUPPLIER = 0,
    WORD_EIK = 1,
    WORD_VAT_NO = 2,
    WORD_IBAN = 3,
    WORD_BIC = 4,
    WORD_NUMBER = 5,
    NUMBER_ISSUED = 6,
    NUMBER_CURRENCY = 12,
    NUMBER_METHOD = 13,
    NUMBER_KIND = 14,
    NUMBER_PAID = 15,
    FIRST_CENTS = 9
};

static int64_t number_or(const model_pick *pick, int64_t otherwise) {
    return pick == NULL ? otherwise : pick->number;
}

static size_t length_of(const char *text) {
    return text == NULL ? 0u : strlen(text);
}

static uint8_t digit_value(char digit) {
    if (digit >= '0' && digit <= '9') return (uint8_t)(digit - '0');
    if (digit >= 'a' && digit <= 'f') return (uint8_t)(digit - 'a' + 10);
    return (uint8_t)(digit - 'A' + 10);
}

static void checksum_of(const char *digits, uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    for (size_t index = 0; index < INVOICES_CHECKSUM_BYTES; index++) {
        checksum[index] = (uint8_t)(digit_value(digits[index * 2u]) << 4 | digit_value(digits[index * 2u + 1u]));
    }
}

static void put_code(char *target, uint8_t *length, const char *code) {
    *length = (uint8_t)length_of(code);
    if (*length > 0u) memcpy(target, code, *length);
}

static void answer_file(const model_run *run, model_expect *want) {
    invoices_submit_file fixed = {.call = *run->prefix, .modified_utc = number_or(run->seen[5], 0),
                                  .size = (uint32_t)run->seen[3]->number, .mime = (uint8_t)run->seen[4]->number,
                                  .path_len = (uint16_t)strlen(run->seen[1]->text),
                                  .drive_id_len = (uint16_t)strlen(run->seen[0]->text)};
    checksum_of(run->seen[2]->text, fixed.checksum);
    invoices_ask_model_put(want, INVOICES_SUBMIT_FILE, &fixed, sizeof fixed);
    invoices_ask_model_append(want, run->seen[1]->text, fixed.path_len);
    invoices_ask_model_append(want, run->seen[0]->text, fixed.drive_id_len);
}

static void answer_waiting(const model_run *run, model_expect *want) {
    invoices_answered_files fixed = {.call = *run->prefix, .offset = (uint32_t)number_or(run->seen[1], 0),
                                     .outcome = INVOICES_OUTCOME_READ,
                                     .include_unreadable = (uint8_t)number_or(run->seen[0], 0)};
    invoices_ask_model_put(want, INVOICES_ANSWERED_FILES, &fixed, sizeof fixed);
}

static void confidence_of(uint32_t packed, uint8_t confidence[INVOICES_FIELDS]) {
    for (uint32_t shift = 0; shift < 32u; shift += 16u) {
        uint32_t field = packed >> shift & 0xFFu;
        if (field != 0u) confidence[field - 1u] = (uint8_t)(packed >> (shift + 8u) & 0xFFu);
    }
}

static void reading_numbers(const model_run *run, invoices_submit_reading *fixed) {
    fixed->issued_day = (int32_t)run->numbers[NUMBER_ISSUED];
    fixed->tax_day = (int32_t)run->numbers[NUMBER_ISSUED + 1];
    fixed->due_day = (int32_t)run->numbers[NUMBER_ISSUED + 2];
    fixed->net_cents = (int32_t)run->numbers[FIRST_CENTS];
    fixed->vat_cents = (int32_t)run->numbers[FIRST_CENTS + 1];
    fixed->gross_cents = (int32_t)run->numbers[FIRST_CENTS + 2];
    fixed->currency = (uint16_t)run->numbers[NUMBER_CURRENCY];
    fixed->method = (uint8_t)run->numbers[NUMBER_METHOD];
    fixed->kind = (uint8_t)run->numbers[NUMBER_KIND];
    fixed->flags = (uint8_t)(run->flags | run->numbers[NUMBER_PAID]);
    put_code(fixed->eik, &fixed->eik_len, run->words[WORD_EIK]);
    put_code(fixed->bic, &fixed->bic_len, run->words[WORD_BIC]);
    put_code(fixed->iban, &fixed->iban_len, run->words[WORD_IBAN]);
}

static void answer_reading(const model_run *run, model_expect *want) {
    const char *note = run->seen[2] == NULL ? NULL : run->seen[2]->text;
    invoices_submit_reading fixed = {.call = *run->prefix, .invoice = (uint32_t)run->seen[0]->number,
                                     .outcome = run->outcome, .review = run->review,
                                     .supplier_len = (uint16_t)length_of(run->words[WORD_SUPPLIER]),
                                     .number_len = (uint16_t)length_of(run->words[WORD_NUMBER]),
                                     .vat_no_len = (uint16_t)length_of(run->words[WORD_VAT_NO]),
                                     .note_len = (uint16_t)length_of(note)};
    reading_numbers(run, &fixed);
    confidence_of(run->confidence, fixed.confidence);
    if (fixed.outcome == INVOICES_READ && fixed.kind == 0u) fixed.kind = INVOICES_KIND_INVOICE;
    invoices_ask_model_put(want, INVOICES_SUBMIT_READING, &fixed, sizeof fixed);
    invoices_ask_model_append(want, run->words[WORD_SUPPLIER], fixed.supplier_len);
    invoices_ask_model_append(want, run->words[WORD_NUMBER], fixed.number_len);
    invoices_ask_model_append(want, run->words[WORD_VAT_NO], fixed.vat_no_len);
    invoices_ask_model_append(want, note, fixed.note_len);
}

static void correct_numbers(const model_run *run, invoices_correct *fixed) {
    fixed->issued_day = (int32_t)run->numbers[NUMBER_ISSUED];
    fixed->tax_day = (int32_t)run->numbers[NUMBER_ISSUED + 1];
    fixed->due_day = (int32_t)run->numbers[NUMBER_ISSUED + 2];
    fixed->net_cents = (int32_t)run->numbers[FIRST_CENTS];
    fixed->vat_cents = (int32_t)run->numbers[FIRST_CENTS + 1];
    fixed->gross_cents = (int32_t)run->numbers[FIRST_CENTS + 2];
    fixed->currency = (uint16_t)run->numbers[NUMBER_CURRENCY];
    fixed->method = (uint8_t)run->numbers[NUMBER_METHOD];
    fixed->kind = (uint8_t)run->numbers[NUMBER_KIND];
    fixed->flags = (uint8_t)run->numbers[NUMBER_PAID];
    put_code(fixed->eik, &fixed->eik_len, run->words[WORD_EIK]);
    put_code(fixed->bic, &fixed->bic_len, run->words[WORD_BIC]);
    put_code(fixed->iban, &fixed->iban_len, run->words[WORD_IBAN]);
}

static void answer_correct(const model_run *run, model_expect *want) {
    invoices_correct fixed = {.call = *run->prefix, .invoice = (uint32_t)run->seen[0]->number, .fields = run->given,
                              .supplier_len = (uint16_t)length_of(run->words[WORD_SUPPLIER]),
                              .number_len = (uint16_t)length_of(run->words[WORD_NUMBER]),
                              .vat_no_len = (uint16_t)length_of(run->words[WORD_VAT_NO])};
    correct_numbers(run, &fixed);
    invoices_ask_model_put(want, INVOICES_CORRECT, &fixed, sizeof fixed);
    invoices_ask_model_append(want, run->words[WORD_SUPPLIER], fixed.supplier_len);
    invoices_ask_model_append(want, run->words[WORD_NUMBER], fixed.number_len);
    invoices_ask_model_append(want, run->words[WORD_VAT_NO], fixed.vat_no_len);
}

static void answer_list(const model_run *run, model_expect *want) {
    const char *supplier = run->seen[3] == NULL ? NULL : run->seen[3]->text;
    invoices_answered_list fixed = {.call = *run->prefix, .from_day = (int32_t)number_or(run->seen[1], 0),
                                    .to_day = (int32_t)number_or(run->seen[2], 0),
                                    .offset = (uint32_t)number_or(run->seen[4], 0),
                                    .supplier_bytes = (uint16_t)length_of(supplier), .outcome = INVOICES_OUTCOME_READ,
                                    .status = (uint8_t)number_or(run->seen[0], INVOICES_LIST_UNPAID)};
    invoices_ask_model_put(want, INVOICES_ANSWERED_LIST, &fixed, sizeof fixed);
    invoices_ask_model_append(want, supplier, fixed.supplier_bytes);
}

static uint32_t invoice_by_checksum(const model_state *state, const uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    uint32_t used = invoices_ask_model_used(state->invoices->n_records, MONEY_INVOICES_CAP);
    for (uint32_t invoice = 1; invoice <= used; invoice++) {
        if (memcmp(state->invoices->records[invoice - 1u].checksum, checksum, INVOICES_CHECKSUM_BYTES) == 0) return invoice;
    }
    return 0;
}

static void answer_get(const model_run *run, model_expect *want) {
    invoices_answered_list fixed = {.call = *run->prefix, .invoice = (uint32_t)number_or(run->seen[0], 0),
                                    .outcome = INVOICES_OUTCOME_READ};
    if (run->seen[1] != NULL) {
        checksum_of(run->seen[1]->text, fixed.checksum);
        fixed.by_md5 = 1;
        fixed.invoice = invoice_by_checksum(run->state, fixed.checksum);
    }
    invoices_ask_model_put(want, INVOICES_ANSWERED_LIST, &fixed, sizeof fixed);
}

static void answer_link(const model_run *run, model_expect *want) {
    const char *note = run->seen[2] == NULL ? NULL : run->seen[2]->text;
    invoices_link_payment fixed = {.call = *run->prefix, .invoice = (uint32_t)run->seen[0]->number,
                                   .entry = (uint32_t)number_or(run->seen[1], 0), .note_len = (uint16_t)length_of(note),
                                   .paid_by = run->seen[1] != NULL ? INVOICES_PAID_BY_LEDGER : INVOICES_PAID_ELSEWHERE};
    invoices_ask_model_put(want, INVOICES_LINK_PAYMENT, &fixed, sizeof fixed);
    invoices_ask_model_append(want, note, fixed.note_len);
}

static void answer_unlink(const model_run *run, model_expect *want) {
    invoices_unlink_payment fixed = {.call = *run->prefix, .invoice = (uint32_t)run->seen[0]->number};
    invoices_ask_model_put(want, INVOICES_UNLINK_PAYMENT, &fixed, sizeof fixed);
}

static void answer_mark(const model_run *run, model_expect *want) {
    invoices_mark_not_invoice fixed = {.call = *run->prefix, .invoice = (uint32_t)run->seen[0]->number,
                                       .note_len = (uint16_t)strlen(run->seen[1]->text)};
    invoices_ask_model_put(want, INVOICES_MARK_NOT_INVOICE, &fixed, sizeof fixed);
    invoices_ask_model_append(want, run->seen[1]->text, fixed.note_len);
}

void invoices_ask_model_answer(const model_run *run, model_expect *want) {
    static void (*const answers[MODEL_TOOLS])(const model_run *, model_expect *) = {
        answer_file, answer_waiting, answer_reading, answer_list, answer_get,
        answer_correct, answer_link, answer_unlink, answer_mark};
    answers[run->call->tool](run, want);
}
