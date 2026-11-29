#include <string.h>

#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

static const ev_type_t *row_of(uint16_t type) {
    size_t at;
    for (at = 0; at < resv_n_types; at++) {
        if (resv_types[at].id == type) return &resv_types[at];
    }
    return NULL;
}

static size_t submitted(const resvtool_run_t *run, uint16_t type, const void *payload, size_t bytes) {
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, row_of(type), payload, bytes)) return 0;
    if (club_submit(&run->ctx->env, &command, run->ctx->facts, RESVTOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) {
        return 0;
    }
    return n_facts < RESVTOOL_FACTS_CAP ? n_facts : RESVTOOL_FACTS_CAP;
}

static resvtool_outcome_t judged(const resvtool_run_t *run, size_t n_facts, uint16_t expected, void *accepted,
                                 size_t accepted_bytes, resv_rejected_t *rejected) {
    size_t at;
    for (at = 0; at < n_facts; at++) {
        const ev_t *fact = &run->ctx->facts[at];
        if (fact->h.type == expected && ev_get(fact, row_of(expected), accepted, accepted_bytes)) {
            return RESVTOOL_ACCEPTED;
        }
        if (ev_get(fact, row_of(RESV_REJECTED), rejected, sizeof *rejected)) return RESVTOOL_REFUSED;
    }
    return RESVTOOL_NOT_RECORDED;
}

static resvtool_outcome_t sent_part(const resvtool_run_t *run, const textparts_part_t *part, resv_rejected_t *rejected) {
    textparts_part_t stored;
    size_t n_facts = submitted(run, RESV_REQUEST_TEXT, part, sizeof *part);
    return judged(run, n_facts, RESV_REQUEST_TEXT_SET, &stored, sizeof stored, rejected);
}

static resvtool_outcome_t sent_text(const resvtool_run_t *run, uint32_t change, uint8_t field, core_str_t text,
                                    resv_rejected_t *rejected) {
    size_t n_parts = textparts_count(text), part;
    textparts_part_t made;
    resvtool_outcome_t outcome = n_parts == 0 ? RESVTOOL_NOT_RECORDED : RESVTOOL_ACCEPTED;
    for (part = 0; part < n_parts && outcome == RESVTOOL_ACCEPTED; part++) {
        if (!textparts_make(text, part, &made)) return RESVTOOL_NOT_RECORDED;
        club_id_from_u32(made.owner, change);
        made.field = field;
        outcome = sent_part(run, &made, rejected);
    }
    return outcome;
}

static void send_texts(const resvtool_run_t *run, const resvtool_ask_t *ask, resvtool_result_t *result) {
    uint8_t field;
    for (field = RESV_TEXT_NAME; field <= RESV_TEXT_REASON; field++) {
        resvtool_outcome_t outcome;
        if ((result->requested.texts & (1u << (field - 1u))) == 0) continue;
        outcome = sent_text(run, result->requested.change, field, ask->text[field - 1u], &result->rejected);
        if (outcome == RESVTOOL_ACCEPTED) continue;
        result->texts = outcome == RESVTOOL_REFUSED ? RESVTOOL_TEXT_REFUSED : RESVTOOL_TEXT_LOST;
        result->text_field = field;
        return;
    }
}

resvtool_result_t resvtool_ask(const resvtool_run_t *run, resvtool_ask_t *ask) {
    resvtool_result_t result;
    size_t n_facts;
    memset(&result, 0, sizeof result);
    ask->request.person = run->ctx->env.call->person;
    ask->request.at_utc = run->ctx->env.call->now_utc;
    n_facts = submitted(run, RESV_REQUEST, &ask->request, sizeof ask->request);
    result.outcome = judged(run, n_facts, RESV_REQUESTED, &result.requested, sizeof result.requested,
                            &result.rejected);
    if (result.outcome == RESVTOOL_ACCEPTED) send_texts(run, ask, &result);
    return result;
}
