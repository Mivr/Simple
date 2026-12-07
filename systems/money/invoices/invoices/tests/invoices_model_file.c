#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_model.h"

enum { SLOT_SUPPLIER = 0, SLOT_VAT_NO = 1, SLOT_NUMBER = 2, SLOT_PATH = 3, SLOT_DRIVE_ID = 4, SLOT_NOTE = 5 };

static const int64_t modified_most = 4102444799LL;

typedef struct model_file_texts {
    model_text path;
    model_text drive_id;
    bool split;
} model_file_texts;

static uint32_t model_known(const money_invoices_slice *slice, const uint8_t *checksum) {
    for (uint32_t invoice = 1; invoice <= invoices_model_used(slice); invoice++) {
        if (memcmp(slice->records[invoice - 1].checksum, checksum, 16) == 0) return invoice;
    }
    return 0;
}

static bool model_file_shape(const invoices_submit_file *file, const model_file_texts *texts, int64_t seconds) {
    bool numbers = file->size >= 1 && seconds > 0 && file->modified_utc >= 0 && file->modified_utc <= modified_most &&
                   file->mime >= 1 && file->mime <= 5;
    bool bytes = model_zero(file->reserved, sizeof file->reserved) && !model_zero(file->checksum, sizeof file->checksum);
    return numbers && bytes && model_text_ok(texts->path) && model_drive_ok(texts->drive_id);
}

static uint8_t model_file_problem(const model_run *run, const invoices_submit_file *file, const model_file_texts *texts) {
    const money_invoices_slice *slice = run->world->invoices;
    if (!texts->split || !model_file_shape(file, texts, run->seconds)) return INVOICES_REJECT_BAD_FIELD;
    if (model_known(slice, file->checksum) != 0) return MODEL_SAME;
    if (invoices_model_used(slice) >= 8192) return INVOICES_REJECT_FULL;
    if (model_free(slice) < (uint32_t)file->path_len + file->drive_id_len) return INVOICES_REJECT_TEXTS_FULL;
    return MODEL_VALID;
}

static void model_files_answer(model_output *output, const invoices_answered_files *answer, const model_file_texts *texts) {
    invoices_answered_files made = *answer;
    model_text none = {.bytes = NULL, .length = 0};
    made.path_len = (uint16_t)(texts->split ? texts->path.length : 0);
    made.drive_id_len = (uint16_t)(texts->split ? texts->drive_id.length : 0);
    invoices_model_put(output, INVOICES_ANSWERED_FILES, &made, sizeof made);
    invoices_model_put_text(output, texts->split ? texts->path : none);
    invoices_model_put_text(output, texts->split ? texts->drive_id : none);
}

typedef struct model_topping {
    uint32_t invoice;
    uint32_t room;
} model_topping;

static bool model_top_up(const model_run *run, model_topping *topping, uint8_t slot, model_text text) {
    invoices_text_set set;
    uint32_t invoice = topping->invoice;
    uint32_t *room = &topping->room;
    uint32_t need = model_need(run->world->invoices, invoice, slot, text.length);
    if (need > *room) return false;
    *room -= need;
    memset(&set, 0, sizeof set);
    set.invoice = invoice;
    set.text_bytes = (uint16_t)text.length;
    set.field = slot == SLOT_PATH ? INVOICES_FIELD_PATH : INVOICES_FIELD_DRIVE_ID;
    invoices_model_put(run->output, INVOICES_TEXT_SET, &set, sizeof set);
    invoices_model_put_text(run->output, text);
    return true;
}

static uint8_t model_top_ups(const model_run *run, uint32_t invoice, const model_file_texts *texts) {
    const money_invoices_record *record = model_record(run->world->invoices, invoice);
    model_topping topping = {.invoice = invoice, .room = model_free(run->world->invoices)};
    uint8_t flags = 0;
    bool whole = true;
    if ((record->text_missing & 8) != 0) {
        flags = INVOICES_FILES_TOPPED_UP;
        whole = model_top_up(run, &topping, SLOT_PATH, texts->path);
    }
    if ((record->text_missing & 16) != 0) {
        flags = INVOICES_FILES_TOPPED_UP;
        whole = model_top_up(run, &topping, SLOT_DRIVE_ID, texts->drive_id) && whole;
    }
    return whole ? flags : (uint8_t)(flags | INVOICES_FILES_TEXT_INCOMPLETE);
}

static void model_file_added(const model_run *run, const invoices_submit_file *file, const model_file_texts *texts) {
    invoices_file_added added;
    memset(&added, 0, sizeof added);
    added.invoice = invoices_model_used(run->world->invoices) + 1;
    added.size = file->size;
    added.modified_utc = file->modified_utc;
    memcpy(added.checksum, file->checksum, 16);
    added.path_len = file->path_len;
    added.drive_id_len = file->drive_id_len;
    added.mime = file->mime;
    invoices_model_put(run->output, INVOICES_FILE_ADDED, &added, sizeof added);
    invoices_model_put_text(run->output, texts->path);
    invoices_model_put_text(run->output, texts->drive_id);
}

static model_file_texts model_file_split(const bench_record *request, const invoices_submit_file *file) {
    model_file_texts texts;
    bool lengths = file->path_len >= 1 && file->path_len <= 255 && file->drive_id_len >= 1 && file->drive_id_len <= 64;
    memset(&texts, 0, sizeof texts);
    texts.split = lengths && model_tail_is(request, sizeof *file, (uint32_t)file->path_len + file->drive_id_len);
    if (!texts.split) return texts;
    texts.path = model_tail(request, sizeof *file, 0, file->path_len);
    texts.drive_id = model_tail(request, sizeof *file, file->path_len, file->drive_id_len);
    return texts;
}

static void model_file_refused(const model_run *run, invoices_answered_files *answer, uint8_t problem) {
    model_reject(run->output, 0, 0, INVOICES_COMMAND_ADD_FILE);
    model_reason(run->output, problem);
    answer->outcome = INVOICES_OUTCOME_REFUSED;
    answer->result = INVOICES_RESULT_NONE;
    answer->refusal = problem;
}

void model_file(const model_run *run) {
    invoices_submit_file file;
    model_file_texts texts;
    invoices_answered_files answer;
    uint8_t problem;
    memcpy(&file, run->request->bytes, sizeof file);
    if (!model_call_ok(&file.call)) return;
    texts = model_file_split(run->request, &file);
    problem = model_file_problem(run, &file, &texts);
    memset(&answer, 0, sizeof answer);
    answer.call = file.call;
    answer.outcome = INVOICES_OUTCOME_DONE;
    answer.result = problem == MODEL_SAME ? INVOICES_RESULT_UNCHANGED : INVOICES_RESULT_DONE;
    if (problem == MODEL_VALID) {
        answer.invoice = invoices_model_used(run->world->invoices) + 1;
        model_file_added(run, &file, &texts);
    } else if (problem == MODEL_SAME) {
        answer.invoice = model_known(run->world->invoices, file.checksum);
        answer.flags = model_top_ups(run, answer.invoice, &texts);
    } else {
        model_file_refused(run, &answer, problem);
    }
    model_files_answer(run->output, &answer, &texts);
}
