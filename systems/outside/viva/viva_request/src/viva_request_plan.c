#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/catalog/bank_limits.h"
#include "systems/outside/viva/viva_request/src/viva_request_part.h"

static bool in_years(int64_t utc) { return utc > 0 && utc < VIVA_REQUEST_UTC_MAX; }

viva_arg viva_request_arg_of(const outcall_go *event) {
    viva_arg arg;
    memcpy(&arg, event->arg, sizeof arg);
    return arg;
}

bool viva_request_go_valid(const outcall_go *event) {
    viva_arg arg = viva_request_arg_of(event);
    if (event->service != VIVA_REQUEST_SERVICE) return false;
    if (event->operation < VIVA_OP_SALES || event->operation > VIVA_OP_TOKEN) return false;
    return in_years(arg.now_utc);
}

bool viva_request_is_search(uint16_t operation) {
    return operation == VIVA_OP_ACCOUNT_TXNS || operation == VIVA_OP_TOKEN;
}

bool viva_request_start_utc(const viva_parse_config *config, int64_t now_utc, int64_t *start_utc) {
    int32_t day = config != NULL ? config->start_day : 0;
    if (config == NULL || start_utc == NULL || !in_years(now_utc)) return false;
    if (config->start_set != 0 && (day < BANK_DAY_MIN || day > BANK_DAY_MAX)) return false;
    if (config->start_set == 0) {
        if (now_utc <= VIVA_REQUEST_DEFAULT_HISTORY_S) return false;
        day = eutime_local_day(now_utc - VIVA_REQUEST_DEFAULT_HISTORY_S, VIVA_REQUEST_UTC_OFFSET_S);
    }
    *start_utc = eutime_local_to_utc(day, VIVA_REQUEST_START_SECOND_OF_DAY, VIVA_REQUEST_UTC_OFFSET_S);
    return in_years(*start_utc);
}

static bool sales_window(viva_request_plan *plan, int64_t start_utc) {
    if (plan->arg.from_utc == 0) {
        plan->from_utc = start_utc;
        plan->to_utc = start_utc + VIVA_REQUEST_START_WINDOW_S;
        return true;
    }
    plan->from_utc = plan->arg.from_utc;
    plan->to_utc = plan->arg.to_utc;
    if (!in_years(plan->from_utc) || !in_years(plan->to_utc) || plan->to_utc <= plan->from_utc) return false;
    return plan->to_utc - plan->from_utc <= VIVA_REQUEST_WINDOW_LIMIT_S;
}

static bool search_window(viva_request_plan *plan, int64_t start_utc) {
    if (plan->arg.page == 0) return false;
    plan->from_utc = plan->arg.from_utc == 0 ? start_utc : plan->arg.from_utc;
    plan->to_utc = plan->arg.to_utc == 0 ? plan->arg.now_utc : plan->arg.to_utc;
    return in_years(plan->from_utc) && in_years(plan->to_utc);
}

bool viva_request_plan_of(const viva_parse_config *config, const outcall_go *event, viva_request_plan *plan) {
    int64_t start_utc = 0;
    memset(plan, 0, sizeof *plan);
    plan->operation = event->operation;
    plan->arg = viva_request_arg_of(event);
    if (!viva_request_go_valid(event) || !viva_request_start_utc(config, plan->arg.now_utc, &start_utc)) return false;
    if (plan->operation == VIVA_OP_SALES) return sales_window(plan, start_utc);
    if (viva_request_is_search(plan->operation)) return search_window(plan, start_utc);
    return true;
}
