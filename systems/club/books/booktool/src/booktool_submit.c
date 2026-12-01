#include <string.h>

#include "systems/club/books/booktool/src/booktool_internal.h"

const ev_type_t *booktool_row(uint16_t type) {
    size_t position;
    for (position = 0; position < bankbook_n_types; position++) {
        if (bankbook_types[position].id == type) return &bankbook_types[position];
    }
    return NULL;
}

static bool rejection_reason(const ev_t *fact, uint8_t *reason) {
    bankbook_rejected_t rejected;
    if (fact->h.type != BANKBOOK_REJECTED) return false;
    if (!ev_get(fact, booktool_row(BANKBOOK_REJECTED), &rejected, sizeof rejected)) return false;
    *reason = rejected.reason;
    return true;
}

static booktool_result_t judge(const ev_t *facts, size_t n_facts, uint16_t expected) {
    booktool_result_t result = {BOOKTOOL_NO_FACT, 0, 0};
    size_t position;
    for (position = 0; position < n_facts; position++) {
        result.fact = position;
        if (facts[position].h.type == expected) {
            result.outcome = BOOKTOOL_ANSWERED;
            return result;
        }
        if (rejection_reason(&facts[position], &result.reason)) {
            result.outcome = BOOKTOOL_REFUSED;
            return result;
        }
    }
    result.fact = 0;
    return result;
}

booktool_result_t booktool_submit(booktool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                  uint16_t expected) {
    booktool_result_t failed = {BOOKTOOL_NOT_RECORDED, 0, 0};
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, booktool_row(type), payload, bytes)) return failed;
    if (club_submit(&ctx->env, &command, ctx->facts, BOOKTOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return failed;
    return judge(ctx->facts, n_facts < BOOKTOOL_FACTS_CAP ? n_facts : BOOKTOOL_FACTS_CAP, expected);
}

bool booktool_fact(const booktool_ctx_t *ctx, const booktool_result_t *result, uint16_t type, void *payload,
                   size_t bytes) {
    if (result->outcome != BOOKTOOL_ANSWERED || result->fact >= BOOKTOOL_FACTS_CAP) return false;
    return ev_get(&ctx->facts[result->fact], booktool_row(type), payload, bytes);
}

bool booktool_send_text(booktool_ctx_t *ctx, uint32_t line, uint8_t field, core_str_t value,
                        booktool_result_t *stopped) {
    size_t n_parts = textparts_count(value), part;
    textparts_part_t made;
    for (part = 0; part < n_parts; part++) {
        if (!textparts_make(value, part, &made)) {
            stopped->outcome = BOOKTOOL_NOT_RECORDED;
            return false;
        }
        club_id_from_u32(made.owner, line);
        made.field = field;
        *stopped = booktool_submit(ctx, BANKBOOK_PUT_TEXT, &made, sizeof made, BANKBOOK_TEXT_SET);
        if (stopped->outcome != BOOKTOOL_ANSWERED) return false;
    }
    return true;
}
