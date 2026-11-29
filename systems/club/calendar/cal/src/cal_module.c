#include "systems/club/calendar/cal/src/cal_internal.h"

static const uint16_t cal_commands[] = {
    CAL_PUT_EVENT,        CAL_PUT_NAME,   CAL_PUT_SLUG,    CAL_PUT_BRAND,      CAL_DROP_EVENT,
    CAL_PUT_EVENT_SERIES, CAL_PUT_SERIES, CAL_DROP_SERIES, CAL_DROP_EVENT_GAP, CAL_DROP_SERIES_GAP,
};

static const uint16_t cal_facts[] = {
    CAL_EVENT_SET, CAL_EVENT_NAMED,      CAL_EVENT_SLUGGED, CAL_BRAND_SET,      CAL_EVENT_REMOVED,
    CAL_REJECTED,  CAL_EVENT_SERIES_SET, CAL_SERIES_SET,    CAL_SERIES_REMOVED,
};

static const uint8_t cal_reads[] = {CLUB_SLICE_CALENDAR};

static const club_fold_t cal_folds[] = {
    {CLUB_SLICE_CALENDAR, sizeof(cal_slice_t), cal_fold, cal_facts, sizeof cal_facts / sizeof cal_facts[0], "cal"},
};

static const club_reactor_t cal_reactors[] = {
    {cal_import_react, cal_commands, sizeof cal_commands / sizeof cal_commands[0], cal_reads, 1, cal_facts,
     sizeof cal_facts / sizeof cal_facts[0], CAL_GAP_REMOVES_MAX, CLUB_RANK_DOMAIN, "cal_import"},
};

const club_module_t cal_module = {
    "cal", cal_types, CAL_TYPE_ROWS, cal_folds, 1, cal_reactors, 1,
};
