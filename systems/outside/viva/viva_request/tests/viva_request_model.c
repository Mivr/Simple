#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_request/tests/viva_request_bench.h"
#include "systems/outside/viva/viva_request/tests/viva_request_model.h"

enum { SERVICE = 1, OFFSET_S = 7200, HISTORY_S = 604800, NOON_S = 43200, FIRST_WINDOW_S = 1800, LIMIT_S = 259200,
       FIRST_DAY = 10957, LAST_DAY = 47481 };

static const int64_t latest = 7258032000;

static bool inside(int64_t utc) { return utc > 0 && utc < latest; }

static bool start_of(const viva_parse_config *config, int64_t now_utc, int64_t *start) {
    int32_t day = config->start_day;
    if (config->start_set != 0 && (day < FIRST_DAY || day > LAST_DAY)) return false;
    if (config->start_set == 0 && now_utc <= HISTORY_S) return false;
    if (config->start_set == 0) day = eutime_local_day(now_utc - HISTORY_S, OFFSET_S);
    *start = eutime_local_to_utc(day, NOON_S, OFFSET_S);
    return inside(*start);
}

static bool sales_window(const viva_arg *arg, int64_t start, model_window *window) {
    window->from_utc = arg->from_utc == 0 ? start : arg->from_utc;
    window->to_utc = arg->from_utc == 0 ? start + FIRST_WINDOW_S : arg->to_utc;
    if (!inside(window->from_utc) || !inside(window->to_utc)) return false;
    return window->to_utc > window->from_utc && window->to_utc - window->from_utc <= LIMIT_S;
}

static bool search_window(const viva_arg *arg, int64_t start, model_window *window) {
    window->from_utc = arg->from_utc == 0 ? start : arg->from_utc;
    window->to_utc = arg->to_utc == 0 ? arg->now_utc : arg->to_utc;
    return arg->page != 0 && inside(window->from_utc) && inside(window->to_utc);
}

static void sales_path(const model_window *window, model_request *expected) {
    char from[MODEL_LOCAL_BYTES + 1];
    char until[MODEL_LOCAL_BYTES + 1];
    (void)model_local(window->from_utc, from);
    (void)model_local(window->to_utc, until);
    (void)snprintf(expected->path, sizeof expected->path, "/api/transactions?dateFrom=%s&dateTo=%s", from, until);
}

static void search(const viva_arg *arg, const model_window *window, model_request *expected) {
    char from[MODEL_ZONED_BYTES + 1];
    char until[MODEL_ZONED_BYTES + 1];
    char wallet[48] = "";
    (void)model_zoned(window->from_utc, from);
    (void)model_zoned(window->to_utc, until);
    if (arg->wallet != 0) (void)snprintf(wallet, sizeof wallet, ",\"WalletId\":%llu", (unsigned long long)arg->wallet);
    (void)snprintf(expected->path, sizeof expected->path,
                   "/dataservices/v2/accounttransactions/Search?PageSize=500&Page=%u&OrderBy=Ascending", arg->page);
    (void)snprintf(expected->body, sizeof expected->body, "{\"DateFrom\":\"%s\",\"DateTo\":\"%s\"%s}", from, until, wallet);
    expected->method = "POST";
    expected->host = "api.vivapayments.com";
    expected->type = "application/json";
    (void)snprintf(expected->auth, sizeof expected->auth, "Bearer %s", fx_token);
}

static void plain_get(const char *path, model_request *expected) {
    (void)snprintf(expected->path, sizeof expected->path, "%s", path);
    model_basic(fx_merchant, fx_api_key, expected->auth);
}

static void token_call(model_request *expected) {
    (void)snprintf(expected->path, sizeof expected->path, "/connect/token");
    (void)snprintf(expected->body, sizeof expected->body, "grant_type=client_credentials");
    model_basic(fx_client, fx_client_secret, expected->auth);
    expected->method = "POST";
    expected->host = "accounts.vivapayments.com";
    expected->type = "application/x-www-form-urlencoded";
    expected->captures = true;
    expected->to_blob = false;
}

static bool usable(const outcall_go *outgoing, const viva_arg *arg) {
    if (outgoing->service != SERVICE || !inside(arg->now_utc)) return false;
    return outgoing->operation >= VIVA_OP_SALES && outgoing->operation <= VIVA_OP_TOKEN;
}

static void shape(model_request *expected) {
    memset(expected, 0, sizeof *expected);
    expected->method = "GET";
    expected->host = "www.vivapayments.com";
    expected->type = "";
    expected->to_blob = true;
}

static bool list_read(const viva_arg *arg, uint16_t operation, int64_t start, model_request *expected) {
    model_window window;
    if (operation == VIVA_OP_WALLETS) plain_get("/api/wallets", expected);
    if (operation == VIVA_OP_BENEFICIARIES) plain_get("/api/bankaccounts", expected);
    if (operation == VIVA_OP_SALES) {
        if (!sales_window(arg, start, &window)) return false;
        sales_path(&window, expected);
        model_basic(fx_merchant, fx_api_key, expected->auth);
    }
    return true;
}

bool model_build(const viva_parse_config *config, const outcall_go *outgoing, model_request *expected) {
    viva_arg arg;
    model_window window;
    int64_t start = 0;
    memcpy(&arg, outgoing->arg, sizeof arg);
    shape(expected);
    if (config == NULL || !usable(outgoing, &arg) || !start_of(config, arg.now_utc, &start)) return false;
    if (outgoing->operation < VIVA_OP_ACCOUNT_TXNS) return list_read(&arg, outgoing->operation, start, expected);
    if (!search_window(&arg, start, &window)) return false;
    search(&arg, &window, expected);
    if (outgoing->operation == VIVA_OP_TOKEN) token_call(expected);
    return true;
}
