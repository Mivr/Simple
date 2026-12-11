#include <string.h>

#include "tools/parity/cases/d1/d1case.h"
#include "tools/parity/cases/d1/case_pull_cold.h"
#include "tools/parity/cases/d1/case_push_book.h"
#include "tools/parity/cases/d1/case_push_cancel.h"
#include "tools/parity/cases/d1/case_push_failed.h"
#include "tools/parity/cases/d1/case_push_limited.h"
#include "tools/parity/cases/d1/case_push_unsure.h"
#include "tools/parity/cases/d1/case_push_update.h"
#include "tools/parity/cases/d1/case_website_change.h"
#include "tools/parity/cases/d1/case_website_missing.h"
#include "tools/parity/cases/d1/case_crash_read.h"
#include "tools/parity/cases/d1/body_changed.h"
#include "tools/parity/cases/d1/body_changed_cancelled.h"
#include "tools/parity/cases/d1/body_changed_none.h"
#include "tools/parity/cases/d1/body_changed_one.h"
#include "tools/parity/cases/d1/body_changed_party.h"
#include "tools/parity/cases/d1/body_check_cancelled.h"
#include "tools/parity/cases/d1/body_check_k7.h"
#include "tools/parity/cases/d1/body_check_k9.h"
#include "tools/parity/cases/d1/body_empty.h"
#include "tools/parity/cases/d1/body_events.h"
#include "tools/parity/cases/d1/body_limited.h"
#include "tools/parity/cases/d1/body_missing_one.h"
#include "tools/parity/cases/d1/body_series.h"
#include "tools/parity/cases/d1/venue_text.h"
#include "tools/parity/outside/parity_outside.h"

typedef struct d1case_body_row {
    const char *path;
    const unsigned char *bytes;
    const size_t *length;
} d1case_body_row;

const d1case_def d1case_cases[] = {
    {"pull_cold", d1case_case_pull_cold, &d1case_case_pull_cold_len, PARITY_OUTSIDE_D1},
    {"push_book", d1case_case_push_book, &d1case_case_push_book_len, PARITY_OUTSIDE_D1},
    {"push_cancel", d1case_case_push_cancel, &d1case_case_push_cancel_len, PARITY_OUTSIDE_D1},
    {"push_failed", d1case_case_push_failed, &d1case_case_push_failed_len, PARITY_OUTSIDE_D1},
    {"push_limited", d1case_case_push_limited, &d1case_case_push_limited_len, PARITY_OUTSIDE_D1},
    {"push_unsure", d1case_case_push_unsure, &d1case_case_push_unsure_len, PARITY_OUTSIDE_D1},
    {"push_update", d1case_case_push_update, &d1case_case_push_update_len, PARITY_OUTSIDE_D1},
    {"website_change", d1case_case_website_change, &d1case_case_website_change_len, PARITY_OUTSIDE_D1},
    {"website_missing", d1case_case_website_missing, &d1case_case_website_missing_len, PARITY_OUTSIDE_D1},
};

const size_t d1case_case_count = sizeof d1case_cases / sizeof d1case_cases[0];


const d1case_def d1case_crash_cases[] = {
    {"crash_read", d1case_case_crash_read, &d1case_case_crash_read_len, PARITY_OUTSIDE_D1},
};

const size_t d1case_crash_count = sizeof d1case_crash_cases / sizeof d1case_crash_cases[0];

static const d1case_body_row bodies[] = {
    {"bodies/changed.json", d1case_body_changed, &d1case_body_changed_len},
    {"bodies/changed_cancelled.json", d1case_body_changed_cancelled, &d1case_body_changed_cancelled_len},
    {"bodies/changed_none.json", d1case_body_changed_none, &d1case_body_changed_none_len},
    {"bodies/changed_one.json", d1case_body_changed_one, &d1case_body_changed_one_len},
    {"bodies/changed_party.json", d1case_body_changed_party, &d1case_body_changed_party_len},
    {"bodies/check_cancelled.json", d1case_body_check_cancelled, &d1case_body_check_cancelled_len},
    {"bodies/check_k7.json", d1case_body_check_k7, &d1case_body_check_k7_len},
    {"bodies/check_k9.json", d1case_body_check_k9, &d1case_body_check_k9_len},
    {"bodies/empty.json", d1case_body_empty, &d1case_body_empty_len},
    {"bodies/events.json", d1case_body_events, &d1case_body_events_len},
    {"bodies/limited.json", d1case_body_limited, &d1case_body_limited_len},
    {"bodies/missing_one.json", d1case_body_missing_one, &d1case_body_missing_one_len},
    {"bodies/series.json", d1case_body_series, &d1case_body_series_len},
};

const d1case_def *d1case_case_named(const char *name) {
    for (size_t index = 0; name != NULL && index < d1case_case_count; index++) {
        if (strcmp(d1case_cases[index].name, name) == 0) return &d1case_cases[index];
    }
    return NULL;
}

const d1case_def *d1case_crash_named(const char *name) {
    for (size_t index = 0; name != NULL && index < d1case_crash_count; index++) {
        if (strcmp(d1case_crash_cases[index].name, name) == 0) return &d1case_crash_cases[index];
    }
    return NULL;
}

core_str_t d1case_text(const d1case_def *def) {
    if (def == NULL) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)def->text, *def->length};
}

core_str_t d1case_venue(void) { return (core_str_t){(const char *)d1case_venue_text, d1case_venue_text_len}; }

bool d1case_body(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        if (!core_str_eq(path, core_str_from_cstr(bodies[index].path))) continue;
        core_buf_put_str(into, (core_str_t){(const char *)bodies[index].bytes, *bodies[index].length});
        return true;
    }
    return false;
}
