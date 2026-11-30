#include <string.h>

#include "systems/club/viva/vivawire/src/vivawire_internal.h"

typedef enum { MARK_METHOD, MARK_HOST, MARK_PATH, MARK_TYPE, MARK_AUTH, MARK_BODY, MARK_END, MARKS } viva_mark_t;

static const char path_sales[] = "/api/transactions?dateFrom=";
static const char path_sales_to[] = "&dateTo=";
static const char path_wallets[] = "/api/wallets";
static const char path_payees[] = "/api/bankaccounts";
static const char path_token[] = "/connect/token";
static const char path_search[] = "/dataservices/v2/accounttransactions/Search?PageSize=500&Page=";
static const char path_search_tail[] = "&OrderBy=Ascending";
static const char type_form[] = "application/x-www-form-urlencoded";
static const char type_json[] = "application/json";
static const char token_body[] = "grant_type=client_credentials";
static const char bearer_prefix[] = "Bearer ";

static void put_text(core_buf_t *scratch, const char *text) {
    core_buf_put_str(scratch, core_str_from_cstr(text));
}

static bool put_local(core_buf_t *scratch, int64_t utc) {
    char text[VIVA_LOCAL_TEXT_BYTES];
    if (viva_local_text(utc, text, sizeof text) != VIVA_LOCAL_TEXT_BYTES) return false;
    core_buf_put(scratch, text, sizeof text);
    return true;
}

static bool put_offset(core_buf_t *scratch, int64_t utc) {
    char text[VIVA_OFFSET_TEXT_BYTES];
    if (viva_offset_text(utc, text, sizeof text) != VIVA_OFFSET_TEXT_BYTES) return false;
    core_buf_put(scratch, text, sizeof text);
    return true;
}

static bool put_basic(core_buf_t *scratch, core_str_t user, core_str_t password) {
    char auth[VIVA_AUTH_MAX_BYTES];
    size_t len = 0;
    bool fine = viva_basic_auth(user, password, auth, sizeof auth, &len);
    if (fine) core_buf_put(scratch, auth, len);
    memset(auth, 0, sizeof auth);
    return fine;
}

static const char *host_of(const viva_plan_t *plan) {
    if (plan->token) return viva_host_accounts;
    return plan->op == VIVA_OP_ACCOUNT_TXNS ? viva_host_api : viva_host_classic;
}

static bool put_path(core_buf_t *scratch, const viva_plan_t *plan) {
    if (plan->token) put_text(scratch, path_token);
    else if (plan->op == VIVA_OP_WALLETS) put_text(scratch, path_wallets);
    else if (plan->op == VIVA_OP_BENEFICIARIES) put_text(scratch, path_payees);
    else if (plan->op == VIVA_OP_ACCOUNT_TXNS) {
        put_text(scratch, path_search);
        core_buf_put_u64(scratch, plan->arg.page);
        put_text(scratch, path_search_tail);
    } else {
        put_text(scratch, path_sales);
        if (!put_local(scratch, plan->from_utc)) return false;
        put_text(scratch, path_sales_to);
        return put_local(scratch, plan->to_utc);
    }
    return true;
}

static void put_type(core_buf_t *scratch, const viva_plan_t *plan) {
    if (plan->token) put_text(scratch, type_form);
    else if (plan->op == VIVA_OP_ACCOUNT_TXNS) put_text(scratch, type_json);
}

static bool put_auth(core_buf_t *scratch, const viva_plan_t *plan, const viva_creds_t *creds) {
    if (plan->token) return put_basic(scratch, creds->client, creds->secret);
    if (plan->op != VIVA_OP_ACCOUNT_TXNS) return put_basic(scratch, creds->merchant, creds->api_key);
    put_text(scratch, bearer_prefix);
    core_buf_put_str(scratch, plan->bearer);
    return true;
}

static bool put_search(core_buf_t *scratch, const viva_plan_t *plan) {
    put_text(scratch, "{\"DateFrom\":\"");
    if (!put_offset(scratch, plan->from_utc)) return false;
    put_text(scratch, "\",\"DateTo\":\"");
    if (!put_offset(scratch, plan->to_utc)) return false;
    put_text(scratch, "\"");
    if (plan->arg.wallet != 0) {
        put_text(scratch, ",\"WalletId\":");
        core_buf_put_u64(scratch, plan->arg.wallet);
    }
    put_text(scratch, "}");
    return true;
}

static bool put_body(core_buf_t *scratch, const viva_plan_t *plan) {
    if (plan->token) put_text(scratch, token_body);
    else if (plan->op == VIVA_OP_ACCOUNT_TXNS) return put_search(scratch, plan);
    return true;
}

static bool write_parts(core_buf_t *scratch, const viva_plan_t *plan, const viva_creds_t *creds, size_t marks[MARKS]) {
    marks[MARK_METHOD] = core_buf_len(scratch);
    put_text(scratch, plan->token || plan->op == VIVA_OP_ACCOUNT_TXNS ? "POST" : "GET");
    marks[MARK_HOST] = core_buf_len(scratch);
    put_text(scratch, host_of(plan));
    marks[MARK_PATH] = core_buf_len(scratch);
    if (!put_path(scratch, plan)) return false;
    marks[MARK_TYPE] = core_buf_len(scratch);
    put_type(scratch, plan);
    marks[MARK_AUTH] = core_buf_len(scratch);
    if (!put_auth(scratch, plan, creds)) return false;
    marks[MARK_BODY] = core_buf_len(scratch);
    if (!put_body(scratch, plan)) return false;
    marks[MARK_END] = core_buf_len(scratch);
    return !core_buf_overflow(scratch);
}

static core_str_t span(const char *base, const size_t marks[MARKS], viva_mark_t from) {
    core_str_t text = {base + marks[from], marks[from + 1] - marks[from]};
    return text;
}

bool viva_request_write(const viva_plan_t *plan, const viva_creds_t *creds, core_buf_t *scratch,
                        club_request_t *request) {
    size_t marks[MARKS];
    const char *base;
    if (!write_parts(scratch, plan, creds, marks)) return false;
    base = core_buf_str(scratch).ptr;
    request->method = span(base, marks, MARK_METHOD);
    request->host = span(base, marks, MARK_HOST);
    request->path = span(base, marks, MARK_PATH);
    request->content_type = span(base, marks, MARK_TYPE);
    request->authorization = span(base, marks, MARK_AUTH);
    request->body = span(base, marks, MARK_BODY);
    return true;
}
