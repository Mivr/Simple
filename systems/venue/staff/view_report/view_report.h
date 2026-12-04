#ifndef SYSTEMS_VENUE_STAFF_VIEW_REPORT_VIEW_REPORT_H
#define SYSTEMS_VENUE_STAFF_VIEW_REPORT_VIEW_REPORT_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/contracts/contracts.h"

enum { VIEW_REPORT_SHAPE_HEAD = 1, VIEW_REPORT_SHAPE_LINE = 2, VIEW_REPORT_SHAPE_TEXT = 3 };

enum {
    VIEW_REPORT_KEY_NAME = 1,
    VIEW_REPORT_KEY_NUMBER = 2,
    VIEW_REPORT_KEY_DAY = 3,
    VIEW_REPORT_KEY_TIME = 4,
    VIEW_REPORT_KEY_HOURS = 5,
    VIEW_REPORT_KEY_MONEY = 6,
    VIEW_REPORT_KEY_COUNT = 7,
    VIEW_REPORT_KEY_TEXT = 8
};

enum {
    VIEW_REPORT_TEXT_BUDGET = 24000,
    VIEW_REPORT_NOT_SHOWN_RESERVE = 128,
    VIEW_REPORT_FINDINGS_CAP = 512,
    VIEW_REPORT_MONTHS_MAX = 4,
    VIEW_REPORT_NIGHTS_MAX = 31,
    VIEW_REPORT_DEFAULT_NIGHTS = 7,
    VIEW_REPORT_DAY_MIN = STAFF_DAY_MIN,
    VIEW_REPORT_DAY_MAX = STAFF_DAY_MAX,
    VIEW_REPORT_SHOWN_DAY_MAX = 84005
};

typedef struct {
    contracts_finding finding[VIEW_REPORT_FINDINGS_CAP];
    contracts_night_cover cover;
    contracts_print print;
    uint8_t night_state[VIEW_REPORT_NIGHTS_MAX];
    uint8_t reserved[1];
} view_report_scratch;

extern const ev_module view_report_module;

#endif
