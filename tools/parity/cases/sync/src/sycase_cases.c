#include <string.h>

#include "tools/parity/cases/sync/sycase.h"
#include "tools/parity/cases/sync/case_arguments.h"
#include "tools/parity/cases/sync/case_now_all.h"
#include "tools/parity/cases/sync/case_now_pos.h"
#include "tools/parity/cases/sync/case_status_all.h"
#include "tools/parity/cases/sync/body_d1_changed.h"
#include "tools/parity/cases/sync/body_d1_empty.h"
#include "tools/parity/cases/sync/body_d1_events.h"
#include "tools/parity/cases/sync/body_d1_series.h"
#include "tools/parity/cases/sync/body_icash_empty.h"
#include "tools/parity/cases/sync/body_icash_groups.h"
#include "tools/parity/cases/sync/body_icash_items.h"
#include "tools/parity/cases/sync/body_icash_login.h"
#include "tools/parity/cases/sync/body_viva_accounttxns.h"
#include "tools/parity/cases/sync/body_viva_bankaccounts.h"
#include "tools/parity/cases/sync/body_viva_none.h"
#include "tools/parity/cases/sync/body_viva_sales.h"
#include "tools/parity/cases/sync/body_viva_sales_none.h"
#include "tools/parity/cases/sync/body_viva_token.h"
#include "tools/parity/cases/sync/body_viva_wallets.h"
#include "tools/parity/cases/sync/venue_text.h"
#include "tools/parity/outside/parity_outside.h"

typedef struct sycase_body_row {
    const char *path;
    const unsigned char *bytes;
    const size_t *length;
} sycase_body_row;

const sycase_def sycase_cases[] = {
    {"arguments", sycase_case_arguments, &sycase_case_arguments_len, PARITY_OUTSIDE_ALL},
    {"now_all", sycase_case_now_all, &sycase_case_now_all_len, PARITY_OUTSIDE_ALL},
    {"now_pos", sycase_case_now_pos, &sycase_case_now_pos_len, PARITY_OUTSIDE_ALL},
    {"status_all", sycase_case_status_all, &sycase_case_status_all_len, PARITY_OUTSIDE_ALL},
};

const size_t sycase_case_count = sizeof sycase_cases / sizeof sycase_cases[0];


static const sycase_body_row bodies[] = {
    {"bodies/d1_changed.json", sycase_body_d1_changed, &sycase_body_d1_changed_len},
    {"bodies/d1_empty.json", sycase_body_d1_empty, &sycase_body_d1_empty_len},
    {"bodies/d1_events.json", sycase_body_d1_events, &sycase_body_d1_events_len},
    {"bodies/d1_series.json", sycase_body_d1_series, &sycase_body_d1_series_len},
    {"bodies/icash_empty.json", sycase_body_icash_empty, &sycase_body_icash_empty_len},
    {"bodies/icash_groups.json", sycase_body_icash_groups, &sycase_body_icash_groups_len},
    {"bodies/icash_items.json", sycase_body_icash_items, &sycase_body_icash_items_len},
    {"bodies/icash_login.json", sycase_body_icash_login, &sycase_body_icash_login_len},
    {"bodies/viva_accounttxns.json", sycase_body_viva_accounttxns, &sycase_body_viva_accounttxns_len},
    {"bodies/viva_bankaccounts.json", sycase_body_viva_bankaccounts, &sycase_body_viva_bankaccounts_len},
    {"bodies/viva_none.json", sycase_body_viva_none, &sycase_body_viva_none_len},
    {"bodies/viva_sales.json", sycase_body_viva_sales, &sycase_body_viva_sales_len},
    {"bodies/viva_sales_none.json", sycase_body_viva_sales_none, &sycase_body_viva_sales_none_len},
    {"bodies/viva_token.json", sycase_body_viva_token, &sycase_body_viva_token_len},
    {"bodies/viva_wallets.json", sycase_body_viva_wallets, &sycase_body_viva_wallets_len},
};

const sycase_def *sycase_case_named(const char *name) {
    for (size_t index = 0; name != NULL && index < sycase_case_count; index++) {
        if (strcmp(sycase_cases[index].name, name) == 0) return &sycase_cases[index];
    }
    return NULL;
}

core_str_t sycase_text(const sycase_def *def) {
    if (def == NULL) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)def->text, *def->length};
}

core_str_t sycase_venue(void) { return (core_str_t){(const char *)sycase_venue_text, sycase_venue_text_len}; }

bool sycase_body(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        if (!core_str_eq(path, core_str_from_cstr(bodies[index].path))) continue;
        core_buf_put_str(into, (core_str_t){(const char *)bodies[index].bytes, *bodies[index].length});
        return true;
    }
    return false;
}
