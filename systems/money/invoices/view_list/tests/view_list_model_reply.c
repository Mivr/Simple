#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/view_list/tests/view_list_model.h"

static const char *const mime_words[] = {"", "pdf", "image", "sheet", "document", "other"};

bool model_broken_text(model_text *text) {
    view_list_model_put(text, "the invoice list is not available.\n");
    return false;
}

static void get_heading(model_text *text, const model_world *world, uint32_t invoice) {
    view_list_model_put(text, "Invoice ");
    model_put_u64(text, invoice);
    view_list_model_put(text, ": ");
    model_put_state(text, world, invoice);
    if (money_invoices_state_of(world->invoices, invoice) == INVOICES_READ) {
        view_list_model_put(text, "; ");
        model_put_pay(text, world, invoice);
        view_list_model_put(text, ", ");
        model_put_due(text, world, invoice);
    }
    view_list_model_put(text, ".\n");
}

static void get_file(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    core_str_t drive = model_slot_text(world, invoice, 18);
    view_list_model_put(text, "File: ");
    model_put_or(text, model_slot_text(world, invoice, 17), model_missing_text(world, invoice, 17), "(incomplete)");
    view_list_model_put(text, " | Drive file ");
    if (drive.len == 0) {
        view_list_model_put(text, "(incomplete)");
    } else {
        view_list_model_put_str(text, drive);
        view_list_model_put(text, " (https://drive.google.com/file/d/");
        view_list_model_put_str(text, drive);
        view_list_model_put(text, "/view)");
    }
    view_list_model_put(text, " | ");
    view_list_model_put(text, record->mime >= 1 && record->mime <= 5 ? mime_words[record->mime] : "");
    view_list_model_put(text, " | ");
    model_put_u64(text, record->size);
    view_list_model_put(text, " bytes | md5 ");
    model_put_hex(text, record->checksum, 16);
    view_list_model_put(text, " | modified ");
    if (record->modified_utc > 0) model_put_time(text, record->modified_utc);
    if (record->modified_utc <= 0) view_list_model_put(text, "unknown");
    view_list_model_put(text, " | found ");
    model_put_time(text, record->seen_utc);
    view_list_model_put(text, "\n");
}

static void get_reading(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    model_put_field_lines(text, world, invoice);
    if (record->reader_state == INVOICES_READ) {
        view_list_model_put(text, (record->flags & INVOICES_FLAG_CLAUDE) != 0 ? "Read by local models and Claude.\n" : "Read by local models.\n");
    }
    if (record->corrected == 0) return;
    view_list_model_put(text, "Corrected by ");
    model_put_person(text, world, record->decided_by);
    view_list_model_put(text, " ");
    model_put_time(text, record->decided_utc);
    view_list_model_put(text, ".\n");
}

static void get_link(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    static const char *const words[] = {"unknown", "requested", "paid", "cancelled"};
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) model_put_cash_entry(text, world, record->paid_ref, true);
    if (record->paid_by != INVOICES_PAID_BY_REQUEST) return;
    view_list_model_put(text, "Payment request ");
    model_put_u64(text, record->paid_ref);
    view_list_model_put(text, ": ");
    view_list_model_put(text, words[model_request_status(world, record->paid_ref)]);
    view_list_model_put(text, ".\n");
}

static void get_note(model_text *text, const model_world *world, uint32_t invoice, uint8_t field) {
    core_str_t note = model_slot_text(world, invoice, field);
    if (note.len == 0 && !model_missing_text(world, invoice, field)) return;
    view_list_model_put(text, field == 19 ? "Reader note: " : "Note: ");
    model_put_or(text, note, model_missing_text(world, invoice, field), "");
    view_list_model_put(text, "\n");
}

static bool get_unknown(const model_call *call, model_text *text) {
    view_list_model_put(text, "No invoice has md5 ");
    model_put_hex(text, call->answered->checksum, 16);
    view_list_model_put(text, ".\n");
    return true;
}

bool view_list_model_get(const model_call *call, model_text *text) {
    const model_world *world = call->world;
    uint32_t invoice = call->answered->invoice;
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    bool read = money_invoices_state_of(world->invoices, invoice) == INVOICES_READ;
    if (invoice == 0) return get_unknown(call, text);
    get_heading(text, world, invoice);
    get_file(text, world, invoice);
    if (read) get_reading(text, world, invoice);
    get_link(text, world, invoice);
    if (read && record->method == INVOICES_METHOD_CASH && model_pay_state(world, invoice) == INVOICES_PAY_UNPAID) {
        model_put_cash_candidates(text, world, invoice);
    }
    model_put_checks(text, world, invoice);
    get_note(text, world, invoice, 19);
    if (record->verdict == 2 || record->paid_by == INVOICES_PAID_ELSEWHERE) get_note(text, world, invoice, 20);
    return true;
}

static bool needs_record(uint16_t tool, uint8_t reason) {
    if (tool == 5 || tool == 7) return reason == INVOICES_REJECT_REQUEST_ACTIVE;
    if (tool == 6) return reason == INVOICES_REJECT_NOT_PAYABLE || reason == INVOICES_REJECT_ALREADY_LINKED;
    return tool == 8 && (reason == INVOICES_REJECT_ALREADY_MARKED || reason == INVOICES_REJECT_LINKED);
}

static bool result_holds(const invoices_answered_list *answered, uint16_t tool) {
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) return answered->refusal >= 1 && answered->refusal <= INVOICES_REJECT_MAX;
    if (answered->result == INVOICES_RESULT_UNCHANGED) return tool == 5 || tool == 6;
    return answered->result == INVOICES_RESULT_DONE && !(tool == 5 && answered->given == 0);
}

static bool change_holds(const model_call *call) {
    const invoices_answered_list *answered = call->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool needs = answered->outcome == INVOICES_OUTCOME_DONE || needs_record(tool, answered->refusal);
    if (answered->supplier_bytes != 0 || !result_holds(answered, tool)) return false;
    return !needs || money_invoices_record_of(call->world->invoices, answered->invoice) != NULL;
}

static bool reads_hold(const model_call *call) {
    const invoices_answered_list *answered = call->answered;
    bool known = money_invoices_record_of(call->world->invoices, answered->invoice) != NULL;
    if (answered->call.ticket.tool == 3) {
        if (answered->status < 1 || answered->status > 4 || answered->supplier_bytes > 120) return false;
        return answered->from_day == 0 || answered->to_day == 0 || answered->to_day >= answered->from_day;
    }
    if (answered->supplier_bytes != 0) return false;
    return answered->by_md5 != 0 ? (answered->invoice == 0 || known) : known;
}

static bool bad_arguments_hold(const invoices_answered_list *answered) {
    return answered->supplier_bytes == 0 && answered->text_bytes != 0 && answered->text_bytes <= 4096;
}

static bool outcome_holds(const model_call *call) {
    const invoices_answered_list *answered = call->answered;
    uint16_t tool = answered->call.ticket.tool;
    if (!call->bound) return false;
    if (answered->outcome < INVOICES_OUTCOME_READ || answered->outcome > INVOICES_OUTCOME_REFUSED || answered->text_bytes != 0) return false;
    if ((tool <= 4) != (answered->outcome == INVOICES_OUTCOME_READ)) return false;
    return tool <= 4 ? reads_hold(call) : change_holds(call);
}

bool view_list_model_reply(const model_call *call, model_text *text, bool *is_error) {
    const invoices_answered_list *answered = call->answered;
    uint16_t tool = answered->call.ticket.tool;
    *is_error = true;
    if (tool < 3 || tool > 8 || (uint32_t)answered->text_bytes + answered->supplier_bytes != call->tail_bytes) return model_broken_text(text);
    if (answered->outcome == INVOICES_OUTCOME_BAD_ARGUMENTS) {
        if (!bad_arguments_hold(answered)) return model_broken_text(text);
        view_list_model_put_bytes(text, call->tail, answered->text_bytes);
        view_list_model_put(text, "\n");
        return true;
    }
    if (!outcome_holds(call)) return model_broken_text(text);
    *is_error = answered->outcome == INVOICES_OUTCOME_REFUSED;
    if (tool == 3) return view_list_model_list(call, text);
    if (tool == 4) return view_list_model_get(call, text);
    return view_list_model_change(call, text, is_error);
}
