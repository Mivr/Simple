#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/view_files/tests/view_files_model.h"

static void warn_incomplete(fmodel_text *text) {
    fmodel_put(text, "Warning: the path or Drive file id was not recorded completely; submit the file again to complete it.\n");
}

static core_str_t tail_part(const fmodel_call *call, uint32_t from, uint32_t length) {
    return (core_str_t){.ptr = (const char *)call->tail + from, .len = length};
}

static void put_known(const fmodel_call *call, fmodel_text *text) {
    const invoices_answered_files *answered = call->answered;
    core_str_t path = tail_part(call, answered->text_bytes, answered->path_len);
    core_str_t drive = tail_part(call, (uint32_t)answered->text_bytes + answered->path_len, answered->drive_id_len);
    core_str_t stored = fmodel_slot_text(call->world, answered->invoice, 18);
    fmodel_put(text, "Already known: invoice ");
    fmodel_put_u64(text, answered->invoice);
    fmodel_put(text, " has the same content; nothing added.\n");
    fmodel_put_file_line(text, call->world, answered->invoice);
    if (stored.len != drive.len || (drive.len > 0 && memcmp(stored.ptr, drive.ptr, drive.len) != 0)) {
        fmodel_put(text, "This copy (Drive file ");
        fmodel_put_str(text, drive);
        fmodel_put(text, ", ");
        fmodel_put_str(text, path);
        fmodel_put(text, ") is not recorded.\n");
    }
    if ((answered->flags & 1u) != 0) warn_incomplete(text);
    if ((answered->flags & 2u) != 0) fmodel_put_warning(text, call->world);
}

static void put_added(const fmodel_call *call, fmodel_text *text) {
    uint32_t invoice = call->answered->invoice;
    fmodel_put(text, "Added invoice ");
    fmodel_put_u64(text, invoice);
    fmodel_put(text, ": waiting to be read.\n");
    fmodel_put_file_line(text, call->world, invoice);
    if (fmodel_missing_text(call->world, invoice, 17) || fmodel_missing_text(call->world, invoice, 18)) warn_incomplete(text);
    fmodel_put_warning(text, call->world);
}

bool fmodel_file(const fmodel_call *call, fmodel_text *text) {
    const invoices_answered_files *answered = call->answered;
    if (answered->outcome == INVOICES_OUTCOME_DONE) {
        if (answered->result == 2) put_known(call, text);
        if (answered->result == 1) put_added(call, text);
        return true;
    }
    if (answered->refusal == INVOICES_REJECT_FULL) {
        fmodel_put(text, "Refused: the invoice list is full (8192 files); nothing changed.\n");
    } else if (answered->refusal == INVOICES_REJECT_TEXTS_FULL) {
        fmodel_put(text, "Refused: the invoice text space is full; nothing changed.\n");
    } else {
        fmodel_put(text, "Refused: the file is not valid (reason ");
        fmodel_put_u64(text, answered->refusal);
        fmodel_put(text, "); nothing changed.\n");
    }
    return true;
}

static const char *const words[] = {"", "", "read", "unreadable", "not an invoice", "skipped"};

static void put_recorded(const fmodel_call *call, fmodel_text *text) {
    const invoices_answered_files *answered = call->answered;
    if (answered->result == 2) {
        fmodel_put(text, "Already recorded; nothing changed.\n");
        return;
    }
    fmodel_put(text, "Recorded the reading of invoice ");
    fmodel_put_u64(text, answered->invoice);
    fmodel_put(text, ": ");
    fmodel_put(text, words[answered->reading_state]);
    fmodel_put(text, ".\n");
}

static void put_refusal(const fmodel_call *call, fmodel_text *text) {
    const invoices_answered_files *answered = call->answered;
    if (answered->refusal == INVOICES_REJECT_PERSON_DECIDED) {
        fmodel_put(text, "Refused: a person already corrected or marked invoice ");
        fmodel_put_u64(text, answered->invoice);
        fmodel_put(text, "; a reading is no longer taken. Nothing changed.\n");
    } else if (answered->refusal == INVOICES_REJECT_ALREADY_READ) {
        fmodel_put(text, "Refused: invoice ");
        fmodel_put_u64(text, answered->invoice);
        fmodel_put(text, " was already read (");
        fmodel_put_state(text, call->world, answered->invoice);
        fmodel_put(text, "); a different reading cannot replace it. A person can correct it with correct_invoice. Nothing changed.\n");
    } else if (answered->refusal == INVOICES_REJECT_TEXTS_FULL) {
        fmodel_put(text, "Refused: the invoice text space is full; nothing changed.\n");
    } else {
        fmodel_put(text, "Refused: the reading is not valid (reason ");
        fmodel_put_u64(text, answered->refusal);
        fmodel_put(text, "); nothing changed.\n");
    }
}

bool fmodel_reading(const fmodel_call *call, fmodel_text *text) {
    const invoices_answered_files *answered = call->answered;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) {
        put_refusal(call, text);
        return true;
    }
    put_recorded(call, text);
    fmodel_put_invoice_line(text, call->world, answered->invoice);
    if ((answered->flags & 4u) != 0) fmodel_put(text, "Warning: the IBAN was not recorded: the list of IBANs is full (1024).\n");
    fmodel_put_checks(text, call->world, answered->invoice);
    if (answered->result == 1) fmodel_put_warning(text, call->world);
    return true;
}
