#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

static bool start_day_of(const viva_parse_config *config, int64_t now_utc, int32_t *day) {
    if (now_utc <= 0) return false;
    if (config->start_set != 0) {
        *day = config->start_day;
        return config->start_day >= BANK_DAY_MIN && config->start_day <= BANK_DAY_MAX;
    }
    if (now_utc <= VIVA_PARSE_DEFAULT_HISTORY_S) return false;
    *day = eutime_local_day(now_utc - VIVA_PARSE_DEFAULT_HISTORY_S, VIVA_PARSE_UTC_OFFSET_S);
    return true;
}

static bool sales_window(const viva_arg *arg, viva_parse_window *window) {
    if (arg->from_utc == 0) {
        window->from_utc = window->start_utc;
        window->to_utc = window->start_utc + VIVA_PARSE_START_WINDOW_S;
        return window->from_utc > 0;
    }
    window->from_utc = arg->from_utc;
    window->to_utc = arg->to_utc;
    if (window->from_utc < 0 || window->to_utc <= window->from_utc) return false;
    return window->to_utc - window->from_utc <= VIVA_PARSE_WINDOW_LIMIT_S;
}

static bool search_window(const viva_arg *arg, viva_parse_window *window) {
    if (arg->page == 0) return false;
    window->from_utc = arg->from_utc == 0 ? window->start_utc : arg->from_utc;
    window->to_utc = arg->to_utc == 0 ? arg->now_utc : arg->to_utc;
    return window->from_utc > 0 && window->to_utc > 0;
}

bool viva_parse_window_of(const viva_parse_config *config, uint16_t operation, const viva_arg *arg,
                          viva_parse_window *window) {
    int32_t day;
    memset(window, 0, sizeof *window);
    if (!start_day_of(config, arg->now_utc, &day)) return false;
    window->start_utc = eutime_local_to_utc(day, VIVA_PARSE_START_SECOND_OF_DAY, VIVA_PARSE_UTC_OFFSET_S);
    if (operation == VIVA_OP_SALES) return sales_window(arg, window);
    if (operation == VIVA_OP_ACCOUNT_TXNS) return search_window(arg, window);
    return true;
}
