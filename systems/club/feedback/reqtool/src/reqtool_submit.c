#include <string.h>

#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static uint32_t created_id(const ev_t *fact) {
    requests_open_t opened;
    requests_comment_t commented;
    if (ev_get(fact, requests_row(REQUESTS_OPENED), &opened, sizeof opened)) return opened.id;
    if (ev_get(fact, requests_row(REQUESTS_COMMENTED), &commented, sizeof commented)) return commented.id;
    return 0;
}

static reqtool_result_t judge(const ev_t *facts, size_t n_facts, uint16_t expected) {
    reqtool_result_t result;
    size_t at;
    memset(&result, 0, sizeof result);
    result.outcome = REQTOOL_NOT_STORED;
    for (at = 0; at < n_facts; at++) {
        if (facts[at].h.type == expected) {
            result.outcome = REQTOOL_STORED;
            result.id = created_id(&facts[at]);
            return result;
        }
        if (ev_get(&facts[at], requests_row(REQUESTS_REJECTED), &result.rejected, sizeof result.rejected)) {
            result.outcome = REQTOOL_REFUSED;
            return result;
        }
    }
    return result;
}

reqtool_result_t reqtool_submit(const reqtool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                uint16_t expected) {
    ev_t command, facts[REQTOOL_FACTS_CAP];
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, requests_row(type), payload, bytes) ||
        club_submit(&ctx->env, &command, facts, REQTOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) {
        n_facts = 0;
    }
    return judge(facts, n_facts < REQTOOL_FACTS_CAP ? n_facts : REQTOOL_FACTS_CAP, expected);
}

static uint16_t part_fact(uint8_t field) {
    if (field == REQUESTS_FIELD_TITLE) return REQUESTS_TITLE_PART;
    if (field == REQUESTS_FIELD_BODY) return REQUESTS_BODY_PART;
    return REQUESTS_COMMENT_PART;
}

bool reqtool_send_text(const reqtool_ctx_t *ctx, uint32_t owner, uint8_t field, core_str_t text) {
    size_t n_parts = textparts_count(text), part;
    textparts_part_t made;
    if (text.len > 0 && n_parts == 0) return false;
    for (part = 0; part < n_parts; part++) {
        if (!textparts_make(text, part, &made)) return false;
        club_id_from_u32(made.owner, owner);
        made.field = field;
        if (reqtool_submit(ctx, REQUESTS_PUT_TEXT, &made, sizeof made, part_fact(field)).outcome != REQTOOL_STORED) {
            return false;
        }
    }
    return true;
}
