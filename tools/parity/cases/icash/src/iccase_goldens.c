#include <string.h>

#include "tools/parity/cases/icash/iccase_goldens.h"
#include "tools/parity/cases/icash/golden_pull_menu.h"
#include "tools/parity/cases/icash/golden_push_add.h"
#include "tools/parity/cases/icash/golden_push_refused.h"
#include "tools/parity/cases/icash/golden_push_add_restart.h"
#include "tools/parity/cases/icash/golden_push_add_unknown.h"
#include "tools/parity/cases/icash/golden_session_expired.h"
#include "tools/parity/cases/icash/golden_limited.h"
#include "tools/parity/cases/icash/golden_restart_want.h"
#include "tools/parity/cases/icash/golden_login_retries.h"
#include "tools/parity/cases/icash/golden_receipt_in_the_drift.h"
#include "tools/parity/cases/icash/golden_push_add_landed.h"

typedef struct golden_row {
    const char *name;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"pull_menu", iccase_golden_pull_menu, &iccase_golden_pull_menu_len},
    {"push_add", iccase_golden_push_add, &iccase_golden_push_add_len},
    {"push_refused", iccase_golden_push_refused, &iccase_golden_push_refused_len},
    {"push_add_restart", iccase_golden_push_add_restart, &iccase_golden_push_add_restart_len},
    {"push_add_unknown", iccase_golden_push_add_unknown, &iccase_golden_push_add_unknown_len},
    {"session_expired", iccase_golden_session_expired, &iccase_golden_session_expired_len},
    {"limited", iccase_golden_limited, &iccase_golden_limited_len},
    {"restart_want", iccase_golden_restart_want, &iccase_golden_restart_want_len},
    {"login_retries", iccase_golden_login_retries, &iccase_golden_login_retries_len},
    {"receipt_in_the_drift", iccase_golden_receipt_in_the_drift, &iccase_golden_receipt_in_the_drift_len},
    {"push_add_landed", iccase_golden_push_add_landed, &iccase_golden_push_add_landed_len},
};

bool iccase_golden_of(const char *name, core_str_t *golden) {
    for (size_t index = 0; name != NULL && golden != NULL && index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].name, name) != 0) continue;
        *golden = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
        return true;
    }
    return false;
}
