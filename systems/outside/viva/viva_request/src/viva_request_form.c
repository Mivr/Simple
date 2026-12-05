#include "systems/outside/viva/viva_request/src/viva_request_part.h"

static const char path_sales[] = "/api/transactions?dateFrom=";
static const char path_sales_to[] = "&dateTo=";
static const char path_wallets[] = "/api/wallets";
static const char path_payees[] = "/api/bankaccounts";
static const char path_token[] = "/connect/token";
static const char path_search[] = "/dataservices/v2/accounttransactions/Search?PageSize=";
static const char path_search_page[] = "&Page=";
static const char path_search_tail[] = "&OrderBy=Ascending";
static const char token_body[] = "grant_type=client_credentials";

static void put_text(core_buf_t *text, const char *literal) { core_buf_put_str(text, core_str_from_cstr(literal)); }

static bool put_local(core_buf_t *text, int64_t utc) {
    char local[VIVA_REQUEST_LOCAL_TEXT_BYTES];
    if (viva_request_local_text(utc, local) != sizeof local) return false;
    core_buf_put(text, local, sizeof local);
    return true;
}

static bool put_offset(core_buf_t *text, int64_t utc) {
    char zoned[VIVA_REQUEST_OFFSET_TEXT_BYTES];
    if (viva_request_offset_text(utc, zoned) != sizeof zoned) return false;
    core_buf_put(text, zoned, sizeof zoned);
    return true;
}

static bool sales_path(const viva_request_plan *plan, core_buf_t *text) {
    put_text(text, path_sales);
    if (!put_local(text, plan->from_utc)) return false;
    put_text(text, path_sales_to);
    return put_local(text, plan->to_utc);
}

static void search_path(const viva_request_plan *plan, core_buf_t *text) {
    put_text(text, path_search);
    core_buf_put_u64(text, VIVA_REQUEST_SEARCH_PAGE_ROWS);
    put_text(text, path_search_page);
    core_buf_put_u64(text, plan->arg.page);
    put_text(text, path_search_tail);
}

bool viva_request_path_text(const viva_request_plan *plan, core_buf_t *text) {
    switch (plan->operation) {
    case VIVA_OP_SALES:
        if (!sales_path(plan, text)) return false;
        break;
    case VIVA_OP_WALLETS: put_text(text, path_wallets); break;
    case VIVA_OP_BENEFICIARIES: put_text(text, path_payees); break;
    case VIVA_OP_ACCOUNT_TXNS: search_path(plan, text); break;
    case VIVA_OP_TOKEN: put_text(text, path_token); break;
    default: return false;
    }
    return !core_buf_overflow(text);
}

static bool search_body(const viva_request_plan *plan, core_buf_t *text) {
    put_text(text, "{\"DateFrom\":\"");
    if (!put_offset(text, plan->from_utc)) return false;
    put_text(text, "\",\"DateTo\":\"");
    if (!put_offset(text, plan->to_utc)) return false;
    put_text(text, "\"");
    if (plan->arg.wallet != 0) {
        put_text(text, ",\"WalletId\":");
        core_buf_put_u64(text, plan->arg.wallet);
    }
    put_text(text, "}");
    return true;
}

bool viva_request_body_text(const viva_request_plan *plan, core_buf_t *text) {
    if (plan->operation == VIVA_OP_ACCOUNT_TXNS && !search_body(plan, text)) return false;
    if (plan->operation == VIVA_OP_TOKEN) put_text(text, token_body);
    return !core_buf_overflow(text);
}
