#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_report.h"

enum { LOOK_AFTER_DAYS = 2 };

typedef struct {
    int32_t monday;
    int64_t to_utc;
    int64_t cursor_utc;
    labourtool_week_t *out;
} week_walk_t;

static void take_gap(week_walk_t *walk, int64_t until_utc) {
    int64_t end = until_utc < walk->to_utc ? until_utc : walk->to_utc;
    if (end - walk->cursor_utc > walk->out->longest_rest_s) walk->out->longest_rest_s = end - walk->cursor_utc;
}

static void take_week_shift(const labourtool_run_t *run, week_walk_t *walk, const labourtool_shift_t *shift) {
    contracts_minutes_t minutes;
    if (shift->start_utc > walk->cursor_utc) take_gap(walk, shift->start_utc);
    if (shift->end_utc > walk->cursor_utc) walk->cursor_utc = shift->end_utc;
    if (eutime_week_monday(shift->night) != walk->monday) return;
    if (!contracts_declared(run->contracts, shift->person, shift->night)) return;
    if (!labourtool_shift_minutes(run, shift, &minutes)) return;
    walk->out->worked += minutes.worked;
    walk->out->converted += minutes.converted;
}

void labourtool_week_totals(const labourtool_run_t *run, uint32_t person, int32_t monday, labourtool_week_t *out) {
    int64_t from_utc = eutime_local_to_utc(monday, 0, CLUB_UTC_OFFSET_S);
    week_walk_t walk = {monday, 0, from_utc, out};
    int64_t look_from = from_utc - (int64_t)LABOURTOOL_WEEK_DAYS * LABOURTOOL_DAY_S, look_to;
    labourtool_shift_t shifts[2];
    int current = 0;
    bool more;
    out->worked = 0;
    out->converted = 0;
    out->longest_rest_s = 0;
    walk.to_utc = eutime_local_to_utc(monday + LABOURTOOL_WEEK_DAYS, 0, CLUB_UTC_OFFSET_S);
    look_to = walk.to_utc + (int64_t)LOOK_AFTER_DAYS * LABOURTOOL_DAY_S;
    more = labourtool_next_shift(run, person, NULL, look_from, look_to, &shifts[0]);
    while (more) {
        take_week_shift(run, &walk, &shifts[current]);
        more = labourtool_next_shift(run, person, &shifts[current], look_from, look_to, &shifts[1 - current]);
        current = 1 - current;
    }
    if (walk.cursor_utc < walk.to_utc) take_gap(&walk, walk.to_utc);
}

static void add_minutes(contracts_minutes_t *sums, const contracts_minutes_t *minutes) {
    sums->worked += minutes->worked;
    sums->night += minutes->night;
    sums->converted += minutes->converted;
}

int32_t labourtool_period_converted(const labourtool_run_t *run, const contracts_contract_t *contract,
                                    int32_t from_day, int32_t to_day, contracts_minutes_t *sums) {
    int64_t from_utc = labourtool_night_start(from_day - 1), to_utc = labourtool_night_start(to_day + 2);
    labourtool_shift_t shifts[2];
    contracts_minutes_t minutes;
    int current = 0;
    bool more = labourtool_next_shift(run, contract->person, NULL, from_utc, to_utc, &shifts[0]);
    sums->worked = 0;
    sums->night = 0;
    sums->converted = 0;
    sums->reserved = 0;
    while (more) {
        const labourtool_shift_t *shift = &shifts[current];
        bool counts = shift->night >= from_day && shift->night <= to_day &&
                      contracts_of(run->contracts, contract->person, shift->night) == contract;
        if (counts && contracts_shift_minutes(shift->start_utc, shift->end_utc, contract->break_minutes, &minutes)) {
            add_minutes(sums, &minutes);
        }
        more = labourtool_next_shift(run, contract->person, shift, from_utc, to_utc, &shifts[1 - current]);
        current = 1 - current;
    }
    return sums->converted;
}
