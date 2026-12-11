#include <string.h>

#include "tools/parity/cases/icash/iccase.h"
#include "tools/parity/cases/icash/case_pull_menu.h"
#include "tools/parity/cases/icash/case_push_add.h"
#include "tools/parity/cases/icash/case_push_refused.h"
#include "tools/parity/cases/icash/case_push_add_restart.h"
#include "tools/parity/cases/icash/case_push_add_unknown.h"
#include "tools/parity/cases/icash/case_session_expired.h"
#include "tools/parity/cases/icash/case_limited.h"
#include "tools/parity/cases/icash/case_restart_want.h"
#include "tools/parity/cases/icash/case_login_retries.h"
#include "tools/parity/cases/icash/case_receipt_in_the_drift.h"
#include "tools/parity/cases/icash/case_push_add_landed.h"
#include "tools/parity/cases/icash/body_login.h"
#include "tools/parity/cases/icash/body_login_again.h"
#include "tools/parity/cases/icash/body_empty.h"
#include "tools/parity/cases/icash/body_groups.h"
#include "tools/parity/cases/icash/body_items.h"
#include "tools/parity/cases/icash/body_completed.h"
#include "tools/parity/cases/icash/body_receipt.h"
#include "tools/parity/cases/icash/body_drift_receipt.h"
#include "tools/parity/cases/icash/body_drift_completed.h"
#include "tools/parity/cases/icash/body_added.h"
#include "tools/parity/cases/icash/body_expired.h"
#include "tools/parity/cases/icash/body_refused.h"
#include "tools/parity/cases/icash/body_limited.h"
#include "tools/parity/cases/icash/body_items_updated.h"
#include "tools/parity/cases/icash/body_updated.h"
#include "tools/parity/cases/icash/body_items_mojito.h"
#include "tools/parity/cases/icash/case_idle_day.h"
#include "tools/parity/cases/icash/case_idle_quarter.h"
#include "tools/parity/cases/icash/case_convert_after.h"
#include "tools/parity/cases/icash/case_convert_whole.h"
#include "tools/parity/cases/icash/case_convert_prep.h"
#include "tools/parity/cases/icash/case_crash_update.h"
#include "tools/parity/cases/icash/case_crash_add_late.h"
#include "tools/parity/cases/icash/case_crash_add_early.h"
#include "tools/parity/cases/icash/case_crash_read.h"
#include "tools/parity/cases/icash/body_venue_groups.h"
#include "tools/parity/cases/icash/body_venue_items_1.h"
#include "tools/parity/cases/icash/body_venue_items_2.h"
#include "tools/parity/cases/icash/body_venue_items_3.h"
#include "tools/parity/cases/icash/venue_text.h"
#include "tools/parity/outside/parity_outside.h"

typedef struct iccase_body_row {
    const char *path;
    const unsigned char *bytes;
    const size_t *length;
} iccase_body_row;

const iccase_def iccase_cases[] = {
    {"pull_menu", iccase_case_pull_menu, &iccase_case_pull_menu_len, PARITY_OUTSIDE_ICASH},
    {"push_add", iccase_case_push_add, &iccase_case_push_add_len, PARITY_OUTSIDE_ICASH},
    {"push_refused", iccase_case_push_refused, &iccase_case_push_refused_len, PARITY_OUTSIDE_ICASH},
    {"push_add_restart", iccase_case_push_add_restart, &iccase_case_push_add_restart_len, PARITY_OUTSIDE_ICASH},
    {"push_add_unknown", iccase_case_push_add_unknown, &iccase_case_push_add_unknown_len, PARITY_OUTSIDE_ICASH},
    {"session_expired", iccase_case_session_expired, &iccase_case_session_expired_len, PARITY_OUTSIDE_ICASH},
    {"limited", iccase_case_limited, &iccase_case_limited_len, PARITY_OUTSIDE_ICASH},
    {"restart_want", iccase_case_restart_want, &iccase_case_restart_want_len, PARITY_OUTSIDE_ICASH},
    {"login_retries", iccase_case_login_retries, &iccase_case_login_retries_len, PARITY_OUTSIDE_ICASH},
    {"receipt_in_the_drift", iccase_case_receipt_in_the_drift, &iccase_case_receipt_in_the_drift_len, PARITY_OUTSIDE_ICASH},
    {"push_add_landed", iccase_case_push_add_landed, &iccase_case_push_add_landed_len, PARITY_OUTSIDE_ICASH},
};

const size_t iccase_case_count = sizeof iccase_cases / sizeof iccase_cases[0];

const iccase_def iccase_idle_day = {"idle_day", iccase_case_idle_day, &iccase_case_idle_day_len, PARITY_OUTSIDE_ICASH};
const iccase_def iccase_idle_ticks = {"idle_day", iccase_case_idle_day, &iccase_case_idle_day_len, 0};
const iccase_def iccase_idle_quarter = {"idle_quarter", iccase_case_idle_quarter, &iccase_case_idle_quarter_len,
                                        PARITY_OUTSIDE_ICASH};

const iccase_def iccase_convert_whole = {"convert_whole", iccase_case_convert_whole, &iccase_case_convert_whole_len,
                                         PARITY_OUTSIDE_ICASH};
const iccase_def iccase_convert_prep = {"convert_prep", iccase_case_convert_prep, &iccase_case_convert_prep_len, PARITY_OUTSIDE_ICASH};
const iccase_def iccase_convert_after = {"convert_after", iccase_case_convert_after, &iccase_case_convert_after_len,
                                         PARITY_OUTSIDE_ICASH};

const iccase_def iccase_crash_cases[] = {
    {"crash_read", iccase_case_crash_read, &iccase_case_crash_read_len, PARITY_OUTSIDE_ICASH},
    {"crash_add_early", iccase_case_crash_add_early, &iccase_case_crash_add_early_len, PARITY_OUTSIDE_ICASH},
    {"crash_add_late", iccase_case_crash_add_late, &iccase_case_crash_add_late_len, PARITY_OUTSIDE_ICASH},
    {"crash_update", iccase_case_crash_update, &iccase_case_crash_update_len, PARITY_OUTSIDE_ICASH},
};

const size_t iccase_crash_count = sizeof iccase_crash_cases / sizeof iccase_crash_cases[0];

static const iccase_body_row bodies[] = {
    {"bodies/login.json", iccase_body_login, &iccase_body_login_len},
    {"bodies/login_again.json", iccase_body_login_again, &iccase_body_login_again_len},
    {"bodies/empty.json", iccase_body_empty, &iccase_body_empty_len},
    {"bodies/groups.json", iccase_body_groups, &iccase_body_groups_len},
    {"bodies/items.json", iccase_body_items, &iccase_body_items_len},
    {"bodies/completed.json", iccase_body_completed, &iccase_body_completed_len},
    {"bodies/receipt.json", iccase_body_receipt, &iccase_body_receipt_len},
    {"bodies/drift_receipt.json", iccase_body_drift_receipt, &iccase_body_drift_receipt_len},
    {"bodies/drift_completed.json", iccase_body_drift_completed, &iccase_body_drift_completed_len},
    {"bodies/added.json", iccase_body_added, &iccase_body_added_len},
    {"bodies/expired.json", iccase_body_expired, &iccase_body_expired_len},
    {"bodies/refused.json", iccase_body_refused, &iccase_body_refused_len},
    {"bodies/limited.html", iccase_body_limited, &iccase_body_limited_len},
    {"bodies/items_updated.json", iccase_body_items_updated, &iccase_body_items_updated_len},
    {"bodies/updated.json", iccase_body_updated, &iccase_body_updated_len},
    {"bodies/items_mojito.json", iccase_body_items_mojito, &iccase_body_items_mojito_len},
    {"bodies/venue_groups.json", iccase_body_venue_groups, &iccase_body_venue_groups_len},
    {"bodies/venue_items_1.json", iccase_body_venue_items_1, &iccase_body_venue_items_1_len},
    {"bodies/venue_items_2.json", iccase_body_venue_items_2, &iccase_body_venue_items_2_len},
    {"bodies/venue_items_3.json", iccase_body_venue_items_3, &iccase_body_venue_items_3_len},
};

const iccase_def *iccase_case_named(const char *name) {
    for (size_t index = 0; name != NULL && index < iccase_case_count; index++) {
        if (strcmp(iccase_cases[index].name, name) == 0) return &iccase_cases[index];
    }
    return NULL;
}

const iccase_def *iccase_crash_named(const char *name) {
    for (size_t index = 0; name != NULL && index < iccase_crash_count; index++) {
        if (strcmp(iccase_crash_cases[index].name, name) == 0) return &iccase_crash_cases[index];
    }
    return NULL;
}

core_str_t iccase_text(const iccase_def *def) {
    if (def == NULL) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)def->text, *def->length};
}

core_str_t iccase_venue(void) { return (core_str_t){(const char *)iccase_venue_text, iccase_venue_text_len}; }

bool iccase_body(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        if (!core_str_eq(path, core_str_from_cstr(bodies[index].path))) continue;
        core_buf_put_str(into, (core_str_t){(const char *)bodies[index].bytes, *bodies[index].length});
        return true;
    }
    return false;
}
