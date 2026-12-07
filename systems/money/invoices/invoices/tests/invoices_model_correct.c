#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_model.h"

enum { SLOT_SUPPLIER = 0, SLOT_VAT_NO = 1, SLOT_NUMBER = 2, PAYMENT_FIELDS = 0x580A, TOUCHING_FIELDS = 0x003F };

static int64_t model_given(const invoices_correct *correct, uint32_t field) {
    int64_t numbers[17] = {0, correct->supplier_len, correct->eik_len, correct->vat_no_len, correct->iban_len,
                           correct->bic_len, correct->number_len, correct->issued_day, correct->tax_day, correct->due_day,
                           correct->net_cents, correct->vat_cents, correct->gross_cents, correct->currency,
                           correct->method, correct->kind, correct->flags & 1};
    return numbers[field];
}

static int64_t model_stored(const money_invoices_record *record, uint32_t field) {
    int64_t numbers[17] = {0, 0, 0, 0, 0, 0, 0, record->issued_day, record->tax_day, record->due_day, record->net_cents,
                           record->vat_cents, record->gross_cents, record->currency, record->method, record->kind,
                           record->flags & 1};
    return numbers[field];
}

static bool model_set_ok(const invoices_correct *correct, uint32_t field) {
    if (field == 15) return correct->kind >= 1 && correct->kind <= 4;
    if (field == 14) return correct->method <= 4;
    if (field == 13) return correct->currency <= 999;
    if (field == 3) return correct->vat_no_len == 0 || correct->vat_no_len >= 4;
    return true;
}

static bool model_fields_ok(const invoices_correct *correct) {
    for (uint32_t field = 1; field <= 16; field++) {
        bool given = (correct->fields >> (field - 1) & 1u) != 0;
        if (given && !model_set_ok(correct, field)) return false;
        if (!given && model_given(correct, field) != 0) return false;
    }
    return true;
}

static bool model_correct_shape(const invoices_correct *correct, const model_parts *parts, int64_t seconds) {
    bool frame = correct->invoice != 0 && correct->fields != 0 && correct->call.ticket.person != 0 && seconds > 0;
    bool bytes = (correct->flags & 0xFE) == 0 && model_zero(correct->reserved, 2);
    if (!frame || !bytes || !model_fields_ok(correct) || !model_parts_ok(parts, 3, 2)) return false;
    return model_codes_ok(correct->eik, correct->eik_len, correct->bic, correct->bic_len) &&
           model_code_ok(INVOICES_FIELD_IBAN, correct->iban, correct->iban_len);
}

static bool model_nothing_new(const money_invoices_record *record, const invoices_correct *correct) {
    if (record->verdict != 1 || (correct->fields & TOUCHING_FIELDS) != 0) return false;
    for (uint32_t field = 7; field <= 16; field++) {
        bool given = (correct->fields >> (field - 1) & 1u) != 0;
        if (given && model_given(correct, field) != model_stored(record, field)) return false;
    }
    return (record->review & correct->fields) == 0;
}

static uint32_t model_correct_need(const money_invoices_slice *slice, const invoices_correct *correct) {
    uint32_t need = 0;
    if ((correct->fields & 1u) != 0) need += model_need(slice, correct->invoice, SLOT_SUPPLIER, correct->supplier_len);
    if ((correct->fields & 4u) != 0) need += model_need(slice, correct->invoice, SLOT_VAT_NO, correct->vat_no_len);
    if ((correct->fields & 32u) != 0) need += model_need(slice, correct->invoice, SLOT_NUMBER, correct->number_len);
    return need;
}

static uint8_t model_correct_standing(const model_world *world, const invoices_correct *correct) {
    const money_invoices_record *record = model_record(world->invoices, correct->invoice);
    uint8_t status;
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    status = record->paid_by == INVOICES_PAID_BY_REQUEST ? invoices_model_request_status(world->bank, record->paid_ref) : 0;
    if ((correct->fields & PAYMENT_FIELDS) != 0 && (status == 1 || status == 2)) return INVOICES_REJECT_REQUEST_ACTIVE;
    if (model_nothing_new(record, correct)) return MODEL_SAME;
    return model_free(world->invoices) < model_correct_need(world->invoices, correct) ? INVOICES_REJECT_TEXTS_FULL : MODEL_VALID;
}

static uint8_t model_correct_problem(const model_run *run, const invoices_correct *correct, const model_parts *parts) {
    int32_t days[3] = {correct->issued_day, correct->tax_day, correct->due_day};
    int32_t cents[3] = {correct->net_cents, correct->vat_cents, correct->gross_cents};
    bool lengths = correct->supplier_len <= 120 && correct->number_len <= 32 && correct->vat_no_len <= 14;
    uint8_t problem;
    if (!lengths || !parts->split || !model_correct_shape(correct, parts, run->seconds)) return INVOICES_REJECT_BAD_FIELD;
    problem = model_values_problem(days, cents);
    return problem != MODEL_VALID ? problem : model_correct_standing(run->world, correct);
}

static void model_correct_numbers(invoices_corrected *made, const invoices_correct *correct) {
    made->invoice = correct->invoice;
    made->person = correct->call.ticket.person;
    made->issued_day = correct->issued_day;
    made->tax_day = correct->tax_day;
    made->due_day = correct->due_day;
    made->net_cents = correct->net_cents;
    made->vat_cents = correct->vat_cents;
    made->gross_cents = correct->gross_cents;
    made->fields = correct->fields;
    made->currency = correct->currency;
    made->supplier_len = correct->supplier_len;
    made->number_len = correct->number_len;
    made->vat_no_len = correct->vat_no_len;
    made->kind = correct->kind;
    made->method = correct->method;
    made->flags = correct->flags;
    made->eik_len = correct->eik_len;
    made->bic_len = correct->bic_len;
    memcpy(made->eik, correct->eik, correct->eik_len);
    memcpy(made->bic, correct->bic, correct->bic_len);
}

static uint8_t model_correct_fact(const model_run *run, const invoices_correct *correct, const model_parts *parts) {
    const money_invoices_record *record = model_record(run->world->invoices, correct->invoice);
    invoices_corrected made;
    uint8_t flags = record->verdict == 2 ? INVOICES_LIST_WAS_MARKED : 0;
    memset(&made, 0, sizeof made);
    model_correct_numbers(&made, correct);
    if (model_iban_lost(run->world->invoices, correct->iban, correct->iban_len)) {
        made.text_missing = 16;
        flags |= INVOICES_LIST_IBANS_FULL;
    } else {
        made.iban_len = correct->iban_len;
        memcpy(made.iban, correct->iban, correct->iban_len);
    }
    invoices_model_put(run->output, INVOICES_CORRECTED, &made, sizeof made);
    for (uint32_t index = 0; index < 3; index++) invoices_model_put_text(run->output, parts->part[index]);
    return flags;
}

static void model_correct_outputs(const model_run *run, const invoices_correct *correct, const model_parts *parts,
                                  invoices_answered_list *answer) {
    uint8_t problem = model_correct_problem(run, correct, parts);
    if (problem == MODEL_SAME) {
        answer->result = INVOICES_RESULT_UNCHANGED;
    } else if (problem == MODEL_VALID) {
        answer->flags = model_correct_fact(run, correct, parts);
    } else {
        model_reject(run->output, correct->invoice, 0, INVOICES_COMMAND_CORRECT);
        model_reason(run->output, problem);
        answer->outcome = INVOICES_OUTCOME_REFUSED;
        answer->result = INVOICES_RESULT_NONE;
        answer->refusal = problem;
    }
}

void model_correct(const model_run *run) {
    static invoices_correct correct;
    static invoices_answered_list answer;
    uint16_t lengths[3];
    model_parts parts;
    memcpy(&correct, run->request->bytes, sizeof correct);
    if (!model_call_ok(&correct.call)) return;
    lengths[0] = correct.supplier_len;
    lengths[1] = correct.number_len;
    lengths[2] = correct.vat_no_len;
    parts = model_split(run->request, sizeof correct, lengths, 3);
    memset(&answer, 0, sizeof answer);
    answer.call = correct.call;
    answer.invoice = model_clamp(correct.invoice, 8192);
    answer.given = correct.fields;
    answer.outcome = INVOICES_OUTCOME_DONE;
    answer.result = INVOICES_RESULT_DONE;
    model_correct_outputs(run, &correct, &parts, &answer);
    invoices_model_put(run->output, INVOICES_ANSWERED_LIST, &answer, sizeof answer);
}
