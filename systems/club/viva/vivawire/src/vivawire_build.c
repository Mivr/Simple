#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivawire/src/vivawire_internal.h"

static bool arguments_ok(const void *session, const club_config_t *config, const club_slices_t *slices,
                         const club_net_wanted_t *wanted, const core_buf_t *scratch, const club_request_t *request) {
    if (session == NULL || config == NULL || slices == NULL || wanted == NULL || scratch == NULL) return false;
    return request != NULL && config->get != NULL && scratch->data != NULL && !scratch->overflow;
}

static bool wanted_ok(const club_net_wanted_t *wanted, viva_plan_t *plan) {
    if (wanted->adapter != CLUB_ADAPTER_VIVA || wanted->op < VIVA_OP_FIRST || wanted->op > VIVA_OP_LAST) return false;
    plan->op = wanted->op;
    memcpy(&plan->arg, wanted->arg, sizeof plan->arg);
    return plan->arg.now_utc > 0;
}

static int64_t start_utc(const viva_creds_t *creds) {
    return eutime_local_to_utc(creds->start_day, VIVA_START_SECOND_OF_DAY, CLUB_UTC_OFFSET_S);
}

static bool sales_window(viva_plan_t *plan, const viva_creds_t *creds) {
    if (plan->arg.from_utc == 0) {
        plan->from_utc = start_utc(creds);
        plan->to_utc = plan->from_utc + VIVA_START_WINDOW_S;
        return plan->from_utc > 0;
    }
    plan->from_utc = plan->arg.from_utc;
    plan->to_utc = plan->arg.to_utc;
    if (plan->from_utc < 0 || plan->to_utc <= plan->from_utc) return false;
    return plan->to_utc - plan->from_utc <= VIVA_WINDOW_LIMIT_S;
}

static bool search_window(viva_plan_t *plan, const viva_creds_t *creds) {
    if (!creds->account_on || plan->arg.page == 0) return false;
    plan->from_utc = plan->arg.from_utc == 0 ? start_utc(creds) : plan->arg.from_utc;
    plan->to_utc = plan->arg.to_utc == 0 ? plan->arg.now_utc : plan->arg.to_utc;
    return plan->from_utc > 0 && plan->to_utc > 0;
}

static bool token_usable(const viva_session_t *session, int64_t now_utc) {
    if (session->token_state != VIVA_TOKEN_OPEN) return false;
    if (session->token_len == 0 || session->token_len > VIVA_TOKEN_MAX_BYTES) return false;
    return session->token_expires_utc > INT64_MIN + VIVA_TOKEN_MARGIN_S &&
           now_utc < session->token_expires_utc - VIVA_TOKEN_MARGIN_S;
}

static bool plan_of(const viva_session_t *session, const viva_creds_t *creds, viva_plan_t *plan) {
    if (plan->op == VIVA_OP_SALES) return sales_window(plan, creds);
    if (plan->op != VIVA_OP_ACCOUNT_TXNS) return true;
    if (!search_window(plan, creds)) return false;
    plan->token = !token_usable(session, plan->arg.now_utc);
    plan->bearer.ptr = session->token;
    plan->bearer.len = plan->token ? 0 : session->token_len;
    return true;
}

static void forget_token(viva_session_t *session) {
    session->token_state = VIVA_TOKEN_NONE;
    session->token_len = 0;
    session->token_expires_utc = 0;
    memset(session->token, 0, sizeof session->token);
}

static void commit(viva_session_t *session, const viva_plan_t *plan, const viva_creds_t *creds) {
    session->sent = plan->token ? VIVA_SENT_TOKEN : VIVA_SENT_OP;
    session->window_from_utc = plan->from_utc;
    session->window_to_utc = plan->to_utc;
    memcpy(session->terminals, creds->terminals, sizeof session->terminals);
    session->n_terminals = creds->n_terminals;
    if (plan->token) forget_token(session);
}

bool viva_build(void *session, const club_config_t *config, const club_slices_t *slices,
                const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    viva_session_t *state = session;
    viva_creds_t creds;
    viva_plan_t plan;
    size_t start;
    bool fine;
    if (!arguments_ok(session, config, slices, wanted, scratch, request)) return false;
    memset(&plan, 0, sizeof plan);
    if (!wanted_ok(wanted, &plan) || !viva_creds_load(config, plan.arg.now_utc, &creds)) return false;
    if (!plan_of(state, &creds, &plan)) return false;
    start = core_buf_len(scratch);
    fine = viva_request_write(&plan, &creds, scratch, request);
    if (fine) commit(state, &plan, &creds);
    else {
        core_buf_truncate(scratch, start);
        scratch->overflow = false;
    }
    memset(&creds, 0, sizeof creds);
    return fine;
}
