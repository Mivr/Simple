#include <string.h>

#include "tools/parity/cases/viva/vvcase.h"
#include "tools/parity/cases/viva/case_limited.h"
#include "tools/parity/cases/viva/case_pull_cold.h"
#include "tools/parity/cases/viva/case_refused.h"
#include "tools/parity/cases/viva/case_restart_want.h"
#include "tools/parity/cases/viva/case_sales_next.h"
#include "tools/parity/cases/viva/case_token_again.h"
#include "tools/parity/cases/viva/case_token_restart.h"
#include "tools/parity/cases/viva/case_idle_day.h"
#include "tools/parity/cases/viva/case_idle_quarter.h"
#include "tools/parity/cases/viva/case_crash_read.h"
#include "tools/parity/cases/viva/case_crash_search.h"
#include "tools/parity/cases/viva/body_accounttxns.h"
#include "tools/parity/cases/viva/body_bankaccounts.h"
#include "tools/parity/cases/viva/body_limited.h"
#include "tools/parity/cases/viva/body_none.h"
#include "tools/parity/cases/viva/body_refused.h"
#include "tools/parity/cases/viva/body_sales.h"
#include "tools/parity/cases/viva/body_sales_next.h"
#include "tools/parity/cases/viva/body_sales_none.h"
#include "tools/parity/cases/viva/body_token.h"
#include "tools/parity/cases/viva/body_venue_bankaccounts.h"
#include "tools/parity/cases/viva/body_venue_wallets.h"
#include "tools/parity/cases/viva/body_wallets.h"
#include "tools/parity/cases/viva/venue_text.h"
#include "tools/parity/outside/parity_outside.h"

typedef struct vvcase_body_row {
    const char *path;
    const unsigned char *bytes;
    const size_t *length;
} vvcase_body_row;

const vvcase_def vvcase_cases[] = {
    {"limited", vvcase_case_limited, &vvcase_case_limited_len, PARITY_OUTSIDE_VIVA},
    {"pull_cold", vvcase_case_pull_cold, &vvcase_case_pull_cold_len, PARITY_OUTSIDE_VIVA},
    {"refused", vvcase_case_refused, &vvcase_case_refused_len, PARITY_OUTSIDE_VIVA},
    {"restart_want", vvcase_case_restart_want, &vvcase_case_restart_want_len, PARITY_OUTSIDE_VIVA},
    {"sales_next", vvcase_case_sales_next, &vvcase_case_sales_next_len, PARITY_OUTSIDE_VIVA},
    {"token_again", vvcase_case_token_again, &vvcase_case_token_again_len, PARITY_OUTSIDE_VIVA},
    {"token_restart", vvcase_case_token_restart, &vvcase_case_token_restart_len, PARITY_OUTSIDE_VIVA},
};

const size_t vvcase_case_count = sizeof vvcase_cases / sizeof vvcase_cases[0];

const vvcase_def vvcase_idle_day = {"idle_day", vvcase_case_idle_day, &vvcase_case_idle_day_len, PARITY_OUTSIDE_VIVA};
const vvcase_def vvcase_idle_quarter = {"idle_quarter", vvcase_case_idle_quarter, &vvcase_case_idle_quarter_len, PARITY_OUTSIDE_VIVA};
const vvcase_def vvcase_idle_ticks = {"idle_day", vvcase_case_idle_day, &vvcase_case_idle_day_len, 0};

const vvcase_def vvcase_crash_cases[] = {
    {"crash_read", vvcase_case_crash_read, &vvcase_case_crash_read_len, PARITY_OUTSIDE_VIVA},
    {"crash_search", vvcase_case_crash_search, &vvcase_case_crash_search_len, PARITY_OUTSIDE_VIVA},
};

const size_t vvcase_crash_count = sizeof vvcase_crash_cases / sizeof vvcase_crash_cases[0];

static const vvcase_body_row bodies[] = {
    {"bodies/accounttxns.json", vvcase_body_accounttxns, &vvcase_body_accounttxns_len},
    {"bodies/bankaccounts.json", vvcase_body_bankaccounts, &vvcase_body_bankaccounts_len},
    {"bodies/limited.html", vvcase_body_limited, &vvcase_body_limited_len},
    {"bodies/none.json", vvcase_body_none, &vvcase_body_none_len},
    {"bodies/refused.json", vvcase_body_refused, &vvcase_body_refused_len},
    {"bodies/sales.json", vvcase_body_sales, &vvcase_body_sales_len},
    {"bodies/sales_next.json", vvcase_body_sales_next, &vvcase_body_sales_next_len},
    {"bodies/sales_none.json", vvcase_body_sales_none, &vvcase_body_sales_none_len},
    {"bodies/token.json", vvcase_body_token, &vvcase_body_token_len},
    {"bodies/venue_bankaccounts.json", vvcase_body_venue_bankaccounts, &vvcase_body_venue_bankaccounts_len},
    {"bodies/venue_wallets.json", vvcase_body_venue_wallets, &vvcase_body_venue_wallets_len},
    {"bodies/wallets.json", vvcase_body_wallets, &vvcase_body_wallets_len},
};

const vvcase_def *vvcase_case_named(const char *name) {
    for (size_t index = 0; name != NULL && index < vvcase_case_count; index++) {
        if (strcmp(vvcase_cases[index].name, name) == 0) return &vvcase_cases[index];
    }
    if (name != NULL && strcmp(name, vvcase_idle_quarter.name) == 0) return &vvcase_idle_quarter;
    if (name != NULL && strcmp(name, vvcase_idle_day.name) == 0) return &vvcase_idle_day;
    return NULL;
}

const vvcase_def *vvcase_crash_named(const char *name) {
    for (size_t index = 0; name != NULL && index < vvcase_crash_count; index++) {
        if (strcmp(vvcase_crash_cases[index].name, name) == 0) return &vvcase_crash_cases[index];
    }
    return NULL;
}

core_str_t vvcase_text(const vvcase_def *def) {
    if (def == NULL) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)def->text, *def->length};
}

core_str_t vvcase_venue(void) { return (core_str_t){(const char *)vvcase_venue_text, vvcase_venue_text_len}; }

bool vvcase_body(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        if (!core_str_eq(path, core_str_from_cstr(bodies[index].path))) continue;
        core_buf_put_str(into, (core_str_t){(const char *)bodies[index].bytes, *bodies[index].length});
        return true;
    }
    return false;
}
