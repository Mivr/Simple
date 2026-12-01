#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

enum { LOOK_AFTER_DAYS = 2 };

typedef struct {
    int32_t monday;
    int64_t from_utc;
    int64_t to_utc;
    int64_t cursor_utc;
    int64_t longest_s;
    int32_t converted;
    bool has_last;
    contracts_item_t last;
} week_t;

static void take_gap(week_t *week, int64_t until_utc) {
    int64_t end = until_utc < week->to_utc ? until_utc : week->to_utc;
    if (end - week->cursor_utc > week->longest_s) week->longest_s = end - week->cursor_utc;
}

static void take_shift(const contracts_walk_t *walk, week_t *week, const contracts_item_t *item) {
    const contracts_contract_t *contract;
    contracts_minutes_t minutes;
    if (item->start_utc > week->cursor_utc) take_gap(week, item->start_utc);
    if (item->end_utc > week->cursor_utc) week->cursor_utc = item->end_utc;
    if (eutime_week_monday(item->night) != week->monday) return;
    contract = contracts_of(walk->slice, item->person, item->night);
    if (contract == NULL || !contracts_employed_kind(contract->kind)) return;
    if (contracts_item_minutes(walk->slice, item, &minutes)) week->converted += minutes.converted;
    week->last = *item;
    week->has_last = true;
}

static void judge_week(const contracts_walk_t *walk, const week_t *week) {
    const contracts_contract_t *contract = contracts_of(walk->slice, week->last.person, week->last.night);
    bool summarised;
    int32_t rest_minutes, week_minutes;
    contracts_finding_t finding;
    if (contract == NULL || !contracts_employed_kind(contract->kind)) return;
    summarised = contracts_summarised_on(contract, week->last.night);
    rest_minutes = summarised ? CONTRACTS_WEEKLY_REST_SUMMARISED : CONTRACTS_WEEKLY_REST_PLAIN;
    week_minutes = summarised ? CONTRACTS_SUMMARISED_WEEK_MAX : CONTRACTS_WORK_DAYS * (int32_t)contract->daily_minutes;
    if (week->longest_s < (int64_t)rest_minutes * CONTRACTS_MINUTE_S) {
        contracts_finding_of(&week->last, CONTRACTS_RULE_WEEKLY_REST_SHORT,
                             (int32_t)(week->longest_s / CONTRACTS_MINUTE_S), &finding);
        contracts_report(walk, &finding);
    }
    if (week->converted > week_minutes) {
        contracts_finding_of(&week->last, CONTRACTS_RULE_WEEK_TOO_LONG, week->converted, &finding);
        contracts_report(walk, &finding);
    }
}

static void start_week(week_t *week, int32_t monday) {
    week->monday = monday;
    week->from_utc = eutime_local_to_utc(monday, 0, CLUB_UTC_OFFSET_S);
    week->to_utc = eutime_local_to_utc(monday + CONTRACTS_WEEK_DAYS, 0, CLUB_UTC_OFFSET_S);
    week->cursor_utc = week->from_utc;
    week->longest_s = 0;
    week->converted = 0;
    week->has_last = false;
}

static void week_findings(const contracts_walk_t *walk, uint32_t person, week_t *week) {
    int64_t from_utc = week->from_utc - (int64_t)CONTRACTS_WEEK_DAYS * CONTRACTS_DAY_S;
    int64_t to_utc = week->to_utc + (int64_t)LOOK_AFTER_DAYS * CONTRACTS_DAY_S;
    contracts_item_t items[2];
    int current = 0;
    bool more = contracts_next_shift(&walk->source, person, NULL, from_utc, to_utc, &items[0]);
    while (more) {
        take_shift(walk, week, &items[current]);
        more = contracts_next_shift(&walk->source, person, &items[current], from_utc, to_utc, &items[1 - current]);
        current = 1 - current;
    }
    if (week->cursor_utc < week->to_utc) take_gap(week, week->to_utc);
    if (week->has_last) judge_week(walk, week);
}

void contracts_walk_weeks(const contracts_walk_t *walk, uint32_t person) {
    week_t week;
    int32_t monday;
    for (monday = eutime_week_monday(walk->from_day); monday != 0 && monday <= walk->to_day;
         monday += CONTRACTS_WEEK_DAYS) {
        start_week(&week, monday);
        week_findings(walk, person, &week);
    }
}
