#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/invoices/src/invoices_glue.h"

bool invoices_reject(ev_out *out, const invoices_request *request, uint8_t reason) {
    invoices_rejected rejected = {.invoice = request->invoice, .reference = request->reference,
                                  .command = request->command, .reason = reason};
    return invoices_emit_rejected(out, &rejected);
}

bool invoices_commit_tail(ev_out *out, unsigned char *tail, const invoices_texts *texts) {
    uint32_t place = 0;
    if (tail == NULL) return false;
    for (uint32_t part = 0; texts != NULL && part < texts->count && part < INVOICES_TEXT_PARTS; part++) {
        if (texts->part[part].len > 0u) memcpy(tail + place, texts->part[part].bytes, texts->part[part].len);
        place += texts->part[part].len;
    }
    ev_commit(out);
    return true;
}

bool invoices_answer_files(ev_out *out, const invoices_answered_files *answer, const invoices_texts *texts) {
    invoices_texts shown = {.count = 0};
    invoices_answered_files made = *answer;
    if (texts != NULL && texts->count == 2u && texts->part[0].len <= INVOICES_PATH_MAX &&
        texts->part[1].len <= INVOICES_DRIVE_ID_MAX) {
        shown = *texts;
    }
    made.invoice = invoices_shown(made.invoice, INVOICES_ID_MAX);
    made.path_len = (uint16_t)shown.part[0].len;
    made.drive_id_len = (uint16_t)shown.part[1].len;
    return invoices_commit_tail(out, invoices_emit_answered_files(out, &made, (uint32_t)made.path_len + made.drive_id_len),
                                &shown);
}

bool invoices_refused(ev_out *out, const invoices_request *request, uint8_t problem) {
    if (problem == INVOICES_VALID || problem == INVOICES_UNCHANGED) return true;
    return invoices_reject(out, request, problem);
}

invoices_answered_list invoices_list_answer(const call_request *call, uint32_t invoice, uint8_t problem) {
    invoices_answered_list answer = {.call = *call, .invoice = invoices_shown(invoice, INVOICES_ID_MAX),
                                     .outcome = INVOICES_OUTCOME_DONE, .result = INVOICES_RESULT_DONE};
    if (problem == INVOICES_UNCHANGED) answer.result = INVOICES_RESULT_UNCHANGED;
    if (problem != INVOICES_VALID && problem != INVOICES_UNCHANGED) {
        answer.outcome = INVOICES_OUTCOME_REFUSED;
        answer.result = INVOICES_RESULT_NONE;
        answer.refusal = problem;
    }
    return answer;
}
