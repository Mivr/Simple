#include <string.h>

#include "systems/club/notify/alerttool/src/alerttool_internal.h"

static const ev_type_t *notify_row(uint16_t type) {
    size_t at;
    for (at = 0; at < notify_n_types; at++) {
        if (notify_types[at].id == type) return &notify_types[at];
    }
    return NULL;
}

static alerttool_result_t judge(const ev_t *facts, size_t n_facts, uint16_t expected) {
    alerttool_result_t result = {ALERTTOOL_NO_FACT, 0};
    notify_rejected_t rejected;
    size_t at;
    for (at = 0; at < n_facts; at++) {
        if (facts[at].h.type == expected) {
            result.outcome = ALERTTOOL_ANSWERED;
            return result;
        }
        if (ev_get(&facts[at], notify_row(NOTIFY_REJECTED), &rejected, sizeof rejected)) {
            result.outcome = ALERTTOOL_REFUSED;
            result.reason = rejected.reason;
            return result;
        }
    }
    return result;
}

alerttool_result_t alerttool_submit(alerttool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                    uint16_t expected) {
    alerttool_result_t failed = {ALERTTOOL_NOT_RECORDED, 0};
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, notify_row(type), payload, bytes)) return failed;
    if (club_submit(&ctx->env, &command, ctx->facts, ALERTTOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return failed;
    return judge(ctx->facts, n_facts < ALERTTOOL_FACTS_CAP ? n_facts : ALERTTOOL_FACTS_CAP, expected);
}

bool alerttool_send_note(alerttool_ctx_t *ctx, uint32_t notification, core_str_t note) {
    size_t n_parts = textparts_count(note), part;
    textparts_part_t made;
    if (n_parts == 0) return false;
    for (part = 0; part < n_parts; part++) {
        if (!textparts_make(note, part, &made)) return false;
        club_id_from_u32(made.owner, notification);
        made.field = NOTIFY_FIELD_NOTE;
        if (alerttool_submit(ctx, NOTIFY_PUT_NOTE, &made, sizeof made, NOTIFY_NOTE_SET).outcome !=
            ALERTTOOL_ANSWERED) {
            return false;
        }
    }
    return true;
}
