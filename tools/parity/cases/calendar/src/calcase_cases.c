#include "tools/parity/cases/calendar/calcase_cases.h"

#include "tools/parity/cases/calendar/case_calendar_tools_list.h"
#include "tools/parity/cases/calendar/case_empty_calendar.h"
#include "tools/parity/cases/calendar/case_typical_calendar.h"
#include "tools/parity/cases/calendar/case_calendar_conformance.h"
#include "tools/parity/cases/calendar/case_nights_find.h"
#include "tools/parity/cases/calendar/case_nights_args.h"
#include "tools/parity/cases/calendar/case_upcoming_lists.h"
#include "tools/parity/cases/calendar/case_series_lists.h"
#include "tools/parity/cases/calendar/case_pages_find.h"
#include "tools/parity/cases/calendar/case_bad_name.h"
#include "tools/parity/cases/calendar/case_bad_series.h"

const char *const calcase_groups[CALCASE_GROUPS] = {
    "lists", "empty", "typical", "conformance", "nights", "upcoming", "series", "pages", "bad", "sweep_upcoming", "sweep_find", "sweep_series"
};

const calcase_case_def calcase_cases[] = {
    {"lists", CALCASE_SEED_EMPTY, CALCASE_FROM_FILE, CALCASE_COMPARE_TOOLS_LIST,
     calcase_case_calendar_tools_list, &calcase_case_calendar_tools_list_len, NULL, NULL},
    {"empty", CALCASE_SEED_EMPTY, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_empty_calendar, &calcase_case_empty_calendar_len, NULL, NULL},
    {"typical", CALCASE_SEED_TYPICAL, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_typical_calendar, &calcase_case_typical_calendar_len, NULL, NULL},
    {"conformance", CALCASE_SEED_CONFORMANCE, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_calendar_conformance, &calcase_case_calendar_conformance_len, NULL, NULL},
    {"nights", CALCASE_SEED_NIGHTS, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_nights_find, &calcase_case_nights_find_len, NULL, NULL},
    {"nights", CALCASE_SEED_NIGHTS, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_nights_args, &calcase_case_nights_args_len, NULL, NULL},
    {"upcoming", CALCASE_SEED_UPCOMING, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_upcoming_lists, &calcase_case_upcoming_lists_len, NULL, NULL},
    {"series", CALCASE_SEED_SERIES, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_series_lists, &calcase_case_series_lists_len, NULL, NULL},
    {"pages", CALCASE_SEED_PAGES, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_pages_find, &calcase_case_pages_find_len, NULL, NULL},
    {"bad", CALCASE_SEED_BAD_NAME, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_bad_name, &calcase_case_bad_name_len, NULL, NULL},
    {"bad", CALCASE_SEED_BAD_SERIES, CALCASE_FROM_FILE, CALCASE_COMPARE_STEPS,
     calcase_case_bad_series, &calcase_case_bad_series_len, NULL, NULL},
    {"sweep_upcoming", CALCASE_SEED_EMPTY, CALCASE_FROM_SWEEP, CALCASE_COMPARE_STEPS,
     NULL, NULL, "calendar.upcoming", ""},
    {"sweep_upcoming", CALCASE_SEED_TYPICAL, CALCASE_FROM_SWEEP, CALCASE_COMPARE_STEPS,
     NULL, NULL, "calendar.upcoming", "-typical"},
    {"sweep_upcoming", CALCASE_SEED_NIGHTS, CALCASE_FROM_SWEEP, CALCASE_COMPARE_STEPS,
     NULL, NULL, "calendar.upcoming", "-nights"},
    {"sweep_find", CALCASE_SEED_EMPTY, CALCASE_FROM_SWEEP, CALCASE_COMPARE_STEPS,
     NULL, NULL, "calendar.find", ""},
    {"sweep_find", CALCASE_SEED_TYPICAL, CALCASE_FROM_SWEEP, CALCASE_COMPARE_STEPS,
     NULL, NULL, "calendar.find", "-typical"},
    {"sweep_find", CALCASE_SEED_NIGHTS, CALCASE_FROM_SWEEP, CALCASE_COMPARE_STEPS,
     NULL, NULL, "calendar.find", "-nights"},
    {"sweep_series", CALCASE_SEED_EMPTY, CALCASE_FROM_SWEEP, CALCASE_COMPARE_STEPS,
     NULL, NULL, "calendar.series", ""},
    {"sweep_series", CALCASE_SEED_TYPICAL, CALCASE_FROM_SWEEP, CALCASE_COMPARE_STEPS,
     NULL, NULL, "calendar.series", "-typical"},
    {"sweep_series", CALCASE_SEED_NIGHTS, CALCASE_FROM_SWEEP, CALCASE_COMPARE_STEPS,
     NULL, NULL, "calendar.series", "-nights"},
};

const size_t calcase_case_count = sizeof calcase_cases / sizeof calcase_cases[0];
