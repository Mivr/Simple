#include <string.h>

#include "systems/club/staff/labourtool/src/labourtool_internal.h"

const ev_type_t *labourtool_row(uint16_t type) {
    size_t position;
    for (position = 0; position < contracts_n_types; position++) {
        if (contracts_types[position].id == type) return &contracts_types[position];
    }
    return NULL;
}

static bool rejection_reason(const ev_t *fact, uint8_t *reason) {
    contracts_rejected_t rejected;
    if (fact->h.type != CONTRACTS_REJECTED) return false;
    if (!ev_get(fact, labourtool_row(CONTRACTS_REJECTED), &rejected, sizeof rejected)) return false;
    *reason = rejected.reason;
    return true;
}

static labourtool_result_t judge(const ev_t *facts, size_t n_facts, uint16_t expected) {
    labourtool_result_t result = {LABOURTOOL_NO_FACT, 0, 0};
    size_t position;
    for (position = 0; position < n_facts; position++) {
        result.fact = position;
        if (facts[position].h.type == expected) {
            result.outcome = LABOURTOOL_ANSWERED;
            return result;
        }
        if (rejection_reason(&facts[position], &result.reason)) {
            result.outcome = LABOURTOOL_REFUSED;
            return result;
        }
    }
    result.fact = 0;
    return result;
}

labourtool_result_t labourtool_submit(labourtool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                      uint16_t expected) {
    labourtool_result_t failed = {LABOURTOOL_NOT_RECORDED, 0, 0};
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, labourtool_row(type), payload, bytes)) return failed;
    if (club_submit(&ctx->env, &command, ctx->facts, LABOURTOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return failed;
    return judge(ctx->facts, n_facts < LABOURTOOL_FACTS_CAP ? n_facts : LABOURTOOL_FACTS_CAP, expected);
}

bool labourtool_fact(const labourtool_ctx_t *ctx, const labourtool_result_t *result, uint16_t type, void *payload,
                     size_t bytes) {
    if (result->outcome != LABOURTOOL_ANSWERED || result->fact >= LABOURTOOL_FACTS_CAP) return false;
    return ev_get(&ctx->facts[result->fact], labourtool_row(type), payload, bytes);
}
