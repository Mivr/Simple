#include <string.h>

#include "tools/parity/cases/calendar/calcase_cases.h"
#include "tools/parity/cases/calendar/calcase_goldens.h"
#include "tools/parity/cases/calendar/golden_lists.h"
#include "tools/parity/cases/calendar/golden_empty.h"
#include "tools/parity/cases/calendar/golden_typical.h"
#include "tools/parity/cases/calendar/golden_conformance.h"
#include "tools/parity/cases/calendar/golden_nights.h"
#include "tools/parity/cases/calendar/golden_upcoming.h"
#include "tools/parity/cases/calendar/golden_series.h"
#include "tools/parity/cases/calendar/golden_pages.h"
#include "tools/parity/cases/calendar/golden_bad.h"
#include "tools/parity/cases/calendar/golden_sweep_upcoming.h"
#include "tools/parity/cases/calendar/golden_sweep_find.h"
#include "tools/parity/cases/calendar/golden_sweep_series.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[CALCASE_GROUPS] = {
    {"lists", calcase_golden_lists, &calcase_golden_lists_len},
    {"empty", calcase_golden_empty, &calcase_golden_empty_len},
    {"typical", calcase_golden_typical, &calcase_golden_typical_len},
    {"conformance", calcase_golden_conformance, &calcase_golden_conformance_len},
    {"nights", calcase_golden_nights, &calcase_golden_nights_len},
    {"upcoming", calcase_golden_upcoming, &calcase_golden_upcoming_len},
    {"series", calcase_golden_series, &calcase_golden_series_len},
    {"pages", calcase_golden_pages, &calcase_golden_pages_len},
    {"bad", calcase_golden_bad, &calcase_golden_bad_len},
    {"sweep_upcoming", calcase_golden_sweep_upcoming, &calcase_golden_sweep_upcoming_len},
    {"sweep_find", calcase_golden_sweep_find, &calcase_golden_sweep_find_len},
    {"sweep_series", calcase_golden_sweep_series, &calcase_golden_sweep_series_len},
};

bool calcase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < CALCASE_GROUPS; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
