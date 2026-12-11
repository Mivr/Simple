#include <string.h>

#include "tools/parity/cases/d1/d1case_goldens.h"
#include "tools/parity/cases/d1/golden_pull_cold.h"
#include "tools/parity/cases/d1/golden_push_book.h"
#include "tools/parity/cases/d1/golden_push_cancel.h"
#include "tools/parity/cases/d1/golden_push_failed.h"
#include "tools/parity/cases/d1/golden_push_limited.h"
#include "tools/parity/cases/d1/golden_push_unsure.h"
#include "tools/parity/cases/d1/golden_push_update.h"
#include "tools/parity/cases/d1/golden_want_restart.h"
#include "tools/parity/cases/d1/golden_website_change.h"
#include "tools/parity/cases/d1/golden_website_missing.h"

typedef struct golden_row {
    const char *name;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"pull_cold", d1case_golden_pull_cold, &d1case_golden_pull_cold_len},
    {"push_book", d1case_golden_push_book, &d1case_golden_push_book_len},
    {"push_cancel", d1case_golden_push_cancel, &d1case_golden_push_cancel_len},
    {"push_failed", d1case_golden_push_failed, &d1case_golden_push_failed_len},
    {"push_limited", d1case_golden_push_limited, &d1case_golden_push_limited_len},
    {"push_unsure", d1case_golden_push_unsure, &d1case_golden_push_unsure_len},
    {"push_update", d1case_golden_push_update, &d1case_golden_push_update_len},
    {"want_restart", d1case_golden_want_restart, &d1case_golden_want_restart_len},
    {"website_change", d1case_golden_website_change, &d1case_golden_website_change_len},
    {"website_missing", d1case_golden_website_missing, &d1case_golden_website_missing_len},
};

bool d1case_golden_of(const char *name, core_str_t *golden) {
    for (size_t index = 0; name != NULL && golden != NULL && index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].name, name) != 0) continue;
        *golden = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
        return true;
    }
    return false;
}
