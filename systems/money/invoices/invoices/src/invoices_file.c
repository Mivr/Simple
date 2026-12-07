#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/invoices/src/invoices_glue.h"

static const int64_t invoices_modified_max = 4102444799LL;

typedef struct invoices_topping {
    const money_invoices_slice *slice;
    uint32_t invoice;
    uint8_t flags;
    uint32_t text_free;
} invoices_topping;

static bool invoices_file_shape(const invoices_submit_file *file, const invoices_texts *texts, int64_t seconds) {
    if (file->size == 0u || seconds <= 0 || file->modified_utc < 0 || file->modified_utc > invoices_modified_max) return false;
    if (file->mime < INVOICES_MIME_PDF || file->mime > INVOICES_MIME_OTHER) return false;
    if (!invoices_zero(file->reserved, sizeof file->reserved) || invoices_zero(file->checksum, sizeof file->checksum)) {
        return false;
    }
    return invoices_text_ok(texts->part[0]) && invoices_drive_id_ok(texts->part[1]);
}

static bool invoices_file_lengths(const invoices_submit_file *file) {
    if (file->path_len < 1u || file->path_len > INVOICES_PATH_MAX) return false;
    return file->drive_id_len >= 1u && file->drive_id_len <= INVOICES_DRIVE_ID_MAX;
}

static uint8_t invoices_file_problem(const money_invoices_slice *slice, const invoices_submit_file *file,
                                     const invoices_texts *texts, int64_t seconds) {
    if (!invoices_file_shape(file, texts, seconds)) return INVOICES_REJECT_BAD_FIELD;
    if (money_invoices_by_checksum(slice, file->checksum) != 0u) return INVOICES_UNCHANGED;
    if (money_invoices_count(slice) >= INVOICES_ID_MAX) return INVOICES_REJECT_FULL;
    if (invoices_text_free(slice) < (uint32_t)file->path_len + file->drive_id_len) return INVOICES_REJECT_TEXTS_FULL;
    return INVOICES_VALID;
}

static invoices_answered_files invoices_file_answer(const invoices_submit_file *file, uint8_t outcome, uint8_t result) {
    invoices_answered_files answer = {.call = file->call, .outcome = outcome, .result = result};
    return answer;
}

static bool invoices_top_up(ev_out *out, invoices_topping *topping, ev_bytes text, uint8_t field) {
    invoices_text_set set = {.invoice = topping->invoice, .text_bytes = (uint16_t)text.len, .field = field};
    invoices_texts single = {.part = {text}, .count = 1};
    uint32_t need = invoices_need(topping->slice, topping->invoice, field, text.len);
    topping->flags |= INVOICES_FILES_TOPPED_UP;
    if (need > topping->text_free) {
        topping->flags |= INVOICES_FILES_TEXT_INCOMPLETE;
        return true;
    }
    topping->text_free -= need;
    return invoices_commit_tail(out, invoices_emit_text_set(out, &set, text.len), &single);
}

static void invoices_file_known(ev_out *out, const money_invoices_slice *slice, const invoices_submit_file *file,
                                const invoices_texts *texts) {
    uint32_t invoice = money_invoices_by_checksum(slice, file->checksum);
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    invoices_topping topping = {.slice = slice, .invoice = invoice, .flags = 0, .text_free = invoices_text_free(slice)};
    invoices_answered_files answer = invoices_file_answer(file, INVOICES_OUTCOME_DONE, INVOICES_RESULT_UNCHANGED);
    if (record == NULL) return;
    if ((record->text_missing & MONEY_INVOICES_MISSING_PATH) != 0 &&
        !invoices_top_up(out, &topping, texts->part[0], INVOICES_FIELD_PATH)) {
        return;
    }
    if ((record->text_missing & MONEY_INVOICES_MISSING_DRIVE_ID) != 0 &&
        !invoices_top_up(out, &topping, texts->part[1], INVOICES_FIELD_DRIVE_ID)) {
        return;
    }
    answer.invoice = invoice;
    answer.flags = topping.flags;
    (void)invoices_answer_files(out, &answer, texts);
}

static void invoices_file_add(ev_out *out, const money_invoices_slice *slice, const invoices_submit_file *file,
                              const invoices_texts *texts) {
    invoices_file_added added = {.invoice = money_invoices_count(slice) + 1u, .size = file->size,
                                 .modified_utc = file->modified_utc, .path_len = file->path_len,
                                 .drive_id_len = file->drive_id_len, .mime = file->mime};
    invoices_answered_files answer = invoices_file_answer(file, INVOICES_OUTCOME_DONE, INVOICES_RESULT_DONE);
    uint32_t tail_bytes = (uint32_t)file->path_len + file->drive_id_len;
    memcpy(added.checksum, file->checksum, sizeof added.checksum);
    if (!invoices_commit_tail(out, invoices_emit_file_added(out, &added, tail_bytes), texts)) return;
    answer.invoice = added.invoice;
    (void)invoices_answer_files(out, &answer, texts);
}

void invoices_on_submit_file(const ev_view *view, const ev_head *head, const invoices_submit_file *event, ev_out *out) {
    const money_invoices_slice *slice = invoices_read_invoices(view);
    uint16_t lengths[2] = {event->path_len, event->drive_id_len};
    invoices_texts texts = {.count = 0};
    invoices_request request = {.command = INVOICES_COMMAND_ADD_FILE};
    invoices_answered_files answer = invoices_file_answer(event, INVOICES_OUTCOME_REFUSED, INVOICES_RESULT_NONE);
    uint8_t problem = INVOICES_REJECT_BAD_FIELD;
    if (slice == NULL || !invoices_call_holds(&event->call)) return;
    if (invoices_file_lengths(event) && invoices_split(view, lengths, 2, &texts)) {
        problem = invoices_file_problem(slice, event, &texts, invoices_seconds(head));
    }
    if (problem == INVOICES_VALID) invoices_file_add(out, slice, event, &texts);
    if (problem == INVOICES_UNCHANGED) invoices_file_known(out, slice, event, &texts);
    if (problem == INVOICES_VALID || problem == INVOICES_UNCHANGED) return;
    answer.refusal = problem;
    if (invoices_reject(out, &request, problem)) (void)invoices_answer_files(out, &answer, &texts);
}
