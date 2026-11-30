#include "systems/club/bank/payreq/src/payreq_internal.h"

static uint8_t part_fields_problem(const textparts_part_t *part, uint32_t *request) {
    if (!payreq_owner_request(part, request)) return PAYREQ_REJECT_BAD_FIELD;
    if (part->field != PAYREQ_FIELD_REASON || !textparts_part_ok(part)) return PAYREQ_REJECT_BAD_FIELD;
    return PAYREQ_VALID;
}

static bool part_fits(const payreq_text_t *text, const textparts_part_t *part) {
    payreq_text_t trial = *text;
    textparts_rc_t outcome = textparts_apply(&trial.state, trial.reason, payreq_reason_room(text), part);
    if (outcome == TEXTPARTS_REFUSED) return false;
    return outcome == TEXTPARTS_MORE || trial.state.len == text->reason_len;
}

static uint8_t part_problem(const payreq_slice_t *slice, const payreq_texts_t *texts, const textparts_part_t *part,
                            uint32_t *request) {
    const payreq_text_t *text;
    uint8_t problem = part_fields_problem(part, request);
    if (problem != PAYREQ_VALID) return problem;
    if (payreq_get(slice, *request) == NULL) return PAYREQ_REJECT_UNKNOWN;
    text = &texts->texts[*request - 1u];
    if (textparts_complete(&text->state)) return PAYREQ_REJECT_TEXT_DONE;
    if (!part_fits(text, part)) return PAYREQ_REJECT_TEXT_ORDER;
    return PAYREQ_VALID;
}

void payreq_react_reason(const payreq_slice_t *slice, const payreq_texts_t *texts, const ev_t *command,
                         rx_emit_t *out) {
    textparts_part_t part;
    uint32_t request = 0;
    uint8_t problem;
    if (!ev_get(command, payreq_row(PAYREQ_PUT_REASON), &part, sizeof part)) return;
    problem = part_problem(slice, texts, &part, &request);
    if (problem != PAYREQ_VALID) {
        payreq_refuse(out, command, request, problem);
        return;
    }
    payreq_emit(out, command, PAYREQ_REASON_SET, &part, sizeof part);
}
