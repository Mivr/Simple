#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

static const char changes_internal_failure[] = "the catalog is not available";

void changes_refused(const changes_reply *reply, const pos_rejected *rejected, changes_answer *answer) {
    changes_refuse(reply, rejected);
    answer->outcome = rejected->reason == POS_REJECT_NO_CHANGE ? POS_OUTCOME_UNCHANGED : POS_OUTCOME_REFUSED;
    answer->reason = rejected->reason;
    answer->other = rejected->other;
}

static void put_text(ev_out *out, unsigned char *tail, const char *text, uint32_t length) {
    if (tail == NULL) return;
    if (length > 0u) memcpy(tail, text, length);
    ev_commit(out);
}

void changes_answer_products(const changes_reply *reply, const changes_answer *answer) {
    pos_answered_products event = {.call = *reply->call, .key = answer->key, .other = answer->other, .group = answer->group,
                                   .tax_group = answer->tax_group, .unit = answer->unit, .outcome = answer->outcome,
                                   .reason = answer->reason};
    put_text(reply->out, changes_emit_answered_products(reply->out, &event, 0), "", 0);
}

void changes_answer_categories(const changes_reply *reply, const changes_answer *answer) {
    pos_answered_categories event = {.call = *reply->call, .group = answer->group, .other = answer->other,
                                     .outcome = answer->outcome, .reason = answer->reason};
    put_text(reply->out, changes_emit_answered_categories(reply->out, &event, 0), "", 0);
}

void changes_answer_broken(const call_request *call, bool products, ev_out *out) {
    uint16_t length = (uint16_t)(sizeof changes_internal_failure - 1u);
    pos_answered_products first = {.call = *call, .outcome = POS_OUTCOME_BROKEN, .text_bytes = length};
    pos_answered_categories second = {.call = *call, .outcome = POS_OUTCOME_BROKEN, .text_bytes = length};
    unsigned char *tail = products ? changes_emit_answered_products(out, &first, length)
                                   : changes_emit_answered_categories(out, &second, length);
    put_text(out, tail, changes_internal_failure, length);
}
