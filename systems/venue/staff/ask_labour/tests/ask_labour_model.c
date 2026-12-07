#include <stdio.h>
#include <string.h>

#include "systems/venue/staff/ask_labour/tests/ask_labour_fuzz.h"

enum { DAY_SECONDS = 86400, HOUR_SECONDS = 3600, HALF_HOUR = 1800, WINTER = 7200, SUMMER = 10800 };
enum { MONTHS_MENU = 9, DAYS_MENU = 10, PERSONS_MENU = 6, OFFSETS_MENU = 6, MOMENTS = 10, FAILS = -1 };

typedef struct model_date {
    const char *text;
    int32_t year;
    int32_t month;
    int32_t day;
} model_date;

typedef struct model_word {
    const char *text;
    int64_t value;
} model_word;

typedef struct model_wall {
    int32_t year;
    int32_t month;
    int32_t day;
    int32_t hour;
    int32_t offset_s;
} model_wall;

static const model_date months[MONTHS_MENU] = {
    {NULL, 0, 0, 0},           {"\"2000-01\"", 2000, 1, 1}, {"\"2026-02\"", 2026, 2, 1},
    {"\"2026-11\"", 2026, 11, 1}, {"\"2026-12\"", 2026, 12, 1}, {"\"2027-02\"", 2027, 2, 1},
    {"\"2027-03\"", 2027, 3, 1}, {"\"2099-12\"", 2099, 12, 1}, {"\"2026-13\"", 0, 0, 0}};

static const model_date days[DAYS_MENU] = {
    {NULL, 0, 0, 0},
    {"\"2000-01-01\"", 2000, 1, 1},
    {"\"2026-02-28\"", 2026, 2, 28},
    {"\"2026-11-01\"", 2026, 11, 1},
    {"\"2026-11-30\"", 2026, 11, 30},
    {"\"2026-12-01\"", 2026, 12, 1},
    {"\"2026-12-31\"", 2026, 12, 31},
    {"\"2099-12-31\"", 2099, 12, 31},
    {"\"2026-02-30\"", 0, 0, 0},
    {"\"1999-12-31\"", 0, 0, 0}};

static const model_date cover_dates[] = {{NULL, 0, 0, 0}, {NULL, 0, 0, 0}, {NULL, 0, 0, 0},
                                         {"\"2026-11-06\"", 2026, 11, 6}, {"\"2026-02-30\"", 0, 0, 0}};

static const model_date cover_froms[] = {{NULL, 0, 0, 0}, {"\"2026-11-01\"", 2026, 11, 1},
                                         {"\"2026-11-30\"", 2026, 11, 30}, {"\"2026-02-30\"", 0, 0, 0}};

static const model_date cover_tos[] = {{NULL, 0, 0, 0},           {"\"2026-11-30\"", 2026, 11, 30},
                                       {"\"2026-12-01\"", 2026, 12, 1}, {"\"2026-12-02\"", 2026, 12, 2},
                                       {"\"2026-12-31\"", 2026, 12, 31}, {"\"2026-10-31\"", 2026, 10, 31},
                                       {"\"2026-02-30\"", 0, 0, 0}};

typedef struct model_menu_of_days {
    const model_date *dates;
    uint8_t count;
} model_menu_of_days;

static const model_menu_of_days cover_menus[3] = {{cover_dates, 5}, {cover_froms, 4}, {cover_tos, 7}};

static const model_date *cover_date(uint8_t which, uint8_t pick) {
    const model_menu_of_days *menu = &cover_menus[which % 3u];
    return &menu->dates[pick % menu->count];
}

const char *model_cover_text(uint8_t which, uint8_t pick) {
    return cover_date(which, pick)->text;
}

int32_t model_cover_value(uint8_t which, uint8_t pick) {
    const model_date *date = cover_date(which, pick);
    return date->year == 0 ? 0 : model_days(date->year, date->month, date->day);
}

bool model_cover_wrong(uint8_t which, uint8_t pick) {
    const model_date *date = cover_date(which, pick);
    return date->text != NULL && date->year == 0;
}

static const model_word persons[PERSONS_MENU] = {{NULL, 0},
                                                 {"1", 1},
                                                 {"2", 2},
                                                 {"\"cai@example.test\"", 3},
                                                 {"\"nobody@example.test\"", FAILS},
                                                 {"200", FAILS}};

static const model_word offsets[OFFSETS_MENU] = {{NULL, 0},     {"0", 0},        {"5", 5},
                                                 {"8192", 8192}, {"8193", FAILS}, {"-1", FAILS}};

static const model_wall walls[MOMENTS - 3] = {{2026, 10, 28, 18, WINTER}, {2026, 11, 30, 23, WINTER},
                                              {2026, 12, 1, 0, WINTER},   {2027, 2, 28, 12, WINTER},
                                              {2026, 7, 15, 12, SUMMER},  {2099, 12, 31, 22, WINTER},
                                              {2000, 1, 1, 0, WINTER}};

int32_t model_days(int32_t year, int32_t month, int32_t day) {
    int32_t shifted = month <= 2 ? year - 1 : year;
    int32_t era = (shifted >= 0 ? shifted : shifted - 399) / 400;
    int32_t year_of_era = shifted - era * 400;
    int32_t day_of_year = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    int32_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * 146097 + day_of_era - 719468;
}

static void model_civil(int32_t count, int32_t *year, int32_t *month) {
    int32_t shifted = count + 719468;
    int32_t era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
    int32_t day_of_era = shifted - era * 146097;
    int32_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    int32_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int32_t month_place = (5 * day_of_year + 2) / 153;
    *month = month_place < 10 ? month_place + 3 : month_place - 9;
    *year = year_of_era + era * 400 + (*month <= 2 ? 1 : 0);
}

int32_t ask_labour_model_month_first(int32_t day) {
    int32_t year = 0;
    int32_t month = 0;
    model_civil(day, &year, &month);
    if (year < 2000 || year > 2099) return 0;
    return model_days(year, month, 1);
}

int32_t model_month_next(int32_t month_first) {
    int32_t year = 0;
    int32_t month = 0;
    if (month_first == 0) return 0;
    model_civil(month_first, &year, &month);
    return month == 12 ? model_days(year + 1, 1, 1) : model_days(year, month + 1, 1);
}

void model_moment(uint8_t pick, int64_t *time_us, int32_t *today) {
    const model_wall *wall = NULL;
    int64_t seconds = 0;
    if (pick % MOMENTS >= MOMENTS - 3) {
        static const int64_t extremes[3] = {INT64_MIN, 0, INT64_MAX};
        *time_us = extremes[pick % MOMENTS - (MOMENTS - 3)];
        *today = *time_us == INT64_MAX ? model_days(2199, 12, 31) : 0;
        return;
    }
    wall = &walls[pick % MOMENTS];
    *today = model_days(wall->year, wall->month, wall->day);
    seconds = (int64_t)*today * DAY_SECONDS + wall->hour * HOUR_SECONDS + HALF_HOUR - wall->offset_s;
    *time_us = seconds * 1000000;
}

void labour_model_choose(model_call *call, const uint8_t *data) {
    static const uint16_t tools[] = {STAFF_TOOL_LIST_CONTRACTS, STAFF_TOOL_SET_CONTRACT, STAFF_TOOL_SET_ROLE,
                                     STAFF_TOOL_GET_LABOUR_REPORT, STAFF_TOOL_GET_STAFF_COVERAGE,
                                     STAFF_TOOL_APPROVE_SCHEDULE, STAFF_TOOL_EXPORT_SCHEDULE};
    memset(call, 0, sizeof *call);
    call->tool = tools[data[0] % (sizeof tools / sizeof tools[0])];
    memcpy(call->picks, data + 1, MODEL_PICKS);
    call->stray = data[1 + MODEL_PICKS] % 8u == 0u;
    model_moment(data[2 + MODEL_PICKS], &call->time_us, &call->today);
}

const char *model_month_text(uint8_t pick) {
    return months[pick % MONTHS_MENU].text;
}

const char *model_day_text(uint8_t pick) {
    return days[pick % DAYS_MENU].text;
}

const char *model_person_text(uint8_t pick) {
    return persons[pick % PERSONS_MENU].text;
}

const char *model_offset_text(uint8_t pick) {
    return offsets[pick % OFFSETS_MENU].text;
}

int32_t model_month_value(uint8_t pick) {
    const model_date *date = &months[pick % MONTHS_MENU];
    return date->year == 0 ? 0 : model_days(date->year, date->month, 1);
}

bool model_month_wrong(uint8_t pick) {
    return pick % MONTHS_MENU == MONTHS_MENU - 1;
}

int64_t model_person_value(uint8_t pick) {
    return persons[pick % PERSONS_MENU].value;
}

int64_t model_offset_value(uint8_t pick) {
    return offsets[pick % OFFSETS_MENU].value;
}

void ask_labour_model_text(model_expect *want, const call_request *prefix, bool report, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    want->exact = true;
    if (report) {
        staff_answered_report answered = {.call = *prefix, .outcome = STAFF_OUTCOME_BAD_ARGUMENTS,
                                          .text_bytes = (uint16_t)length};
        want->kind = STAFF_ANSWERED_REPORT;
        want->bytes = (uint32_t)sizeof answered + length;
        memcpy(want->payload, &answered, sizeof answered);
        memcpy(want->payload + sizeof answered, text, length);
        return;
    }
    staff_answered_records answered = {.call = *prefix, .outcome = STAFF_OUTCOME_BAD_ARGUMENTS,
                                       .text_bytes = (uint16_t)length};
    want->kind = STAFF_ANSWERED_RECORDS;
    want->bytes = (uint32_t)sizeof answered + length;
    memcpy(want->payload, &answered, sizeof answered);
    memcpy(want->payload + sizeof answered, text, length);
}
