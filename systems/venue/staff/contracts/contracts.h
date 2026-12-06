#ifndef SYSTEMS_VENUE_STAFF_CONTRACTS_CONTRACTS_H
#define SYSTEMS_VENUE_STAFF_CONTRACTS_CONTRACTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    CONTRACTS_CAP = 64,
    CONTRACTS_ROLES_CAP = SHIFTS_POSITIONS_CAP,
    CONTRACTS_APPROVALS_CAP = 240,
    CONTRACTS_ROWS_CAP = 8192,
    CONTRACTS_STAGING_CAP = 256,
    CONTRACTS_BATCH_ROWS = 8,
    CONTRACTS_BOOK_BYTES = 281824,
    CONTRACTS_PART_TIME_MINUTES_MIN = 60,
    CONTRACTS_PART_TIME_MINUTES_MAX = 479,
    CONTRACTS_FULL_TIME_MINUTES = 480,
    CONTRACTS_BREAK_AFTER_MINUTES = 360,
    CONTRACTS_SHIFT_MAX_MINUTES = 1440,
    CONTRACTS_LOAD_RECEIPTS_PER_HOUR = 45,
    CONTRACTS_TURNOVER_PER_HOUR_CENTS = 30000,
    CONTRACTS_HOURS = 24,
    CONTRACTS_REGISTERS = 2,
    CONTRACTS_COVER_RULES = 3,
    CONTRACTS_NO_HOUR = 255,
    CONTRACTS_UTC_OFFSET_S = VENUE_CALENDAR_UTC_OFFSET_S,
    CONTRACTS_NIGHT_WORKER = 1
};

typedef enum contracts_rule {
    CONTRACTS_RULE_SHIFT_TOO_LONG = 1,
    CONTRACTS_RULE_REST_SHORT = 2,
    CONTRACTS_RULE_WEEKLY_REST_SHORT = 3,
    CONTRACTS_RULE_WEEK_TOO_LONG = 4,
    CONTRACTS_RULE_ABOVE_NORM = 5,
    CONTRACTS_RULE_BELOW_NORM = 6,
    CONTRACTS_RULE_OUTSIDE_CONTRACT = 7,
    CONTRACTS_RULE_NO_MEDICAL = 8,
    CONTRACTS_RULE_NOT_REGISTERED = 9,
    CONTRACTS_RULE_NOT_DECLARED = 10,
    CONTRACTS_RULE_CIVIL_ON_SHIFT = 11,
    CONTRACTS_RULE_NOT_APPROVED = 12,
    CONTRACTS_RULE_TIMES_NOT_CONFIRMED = 13,
    CONTRACTS_RULE_APPROVED_LATE = 14,
    CONTRACTS_RULE_CHANGED_SINCE_APPROVAL = 15
} contracts_rule;

typedef enum contracts_cover_register { CONTRACTS_COVER_BAR = 0, CONTRACTS_COVER_DOOR = 1 } contracts_cover_register;

typedef enum contracts_cover_rule {
    CONTRACTS_COVER_PRESENCE = 0,
    CONTRACTS_COVER_LOAD = 1,
    CONTRACTS_COVER_TURNOVER = 2
} contracts_cover_rule;

typedef struct contracts_book {
    staff_contract contract[CONTRACTS_CAP];
    staff_role role[CONTRACTS_ROLES_CAP];
    staff_approval approval[CONTRACTS_APPROVALS_CAP];
    int32_t approved_on[CONTRACTS_APPROVALS_CAP];
    staff_schedule_row row[CONTRACTS_ROWS_CAP];
    staff_schedule_row staging[CONTRACTS_STAGING_CAP];
    int32_t staging_month;
    uint32_t n_staged;
    uint32_t n_contracts;
    uint32_t n_approvals;
    uint32_t n_rows;
    uint32_t n_rejected;
    uint32_t n_approvals_made;
    uint32_t reserved;
} contracts_book;

typedef struct contracts_state {
    contracts_book book;
} contracts_state;

typedef struct contracts_world {
    const contracts_book *book;
    const shifts_reader *reader;
} contracts_world;

typedef struct contracts_rows_page {
    const staff_schedule_row **rows;
    size_t skip;
    size_t cap;
} contracts_rows_page;

typedef struct contracts_minutes {
    int32_t worked;
    int32_t night;
    int32_t converted;
    int32_t reserved;
} contracts_minutes;

typedef struct contracts_print {
    uint32_t shifts;
    uint32_t minutes;
    uint64_t hash;
} contracts_print;

typedef struct contracts_finding {
    int32_t night;
    uint32_t person;
    uint8_t rule;
    uint8_t reserved[3];
    int32_t value;
    uint32_t event_first;
    uint8_t position;
    uint8_t slot;
    uint16_t reserved_tail;
} contracts_finding;

typedef struct contracts_range {
    int32_t from_day;
    int32_t to_day;
} contracts_range;

typedef struct contracts_found {
    contracts_finding *items;
    size_t cap;
    size_t matched;
} contracts_found;

typedef void (*contracts_visit_fn)(void *context, const contracts_finding *finding);

typedef struct contracts_walk {
    const contracts_world *world;
    contracts_range range;
    bool blocking_only;
    contracts_visit_fn visit;
    void *context;
} contracts_walk;

typedef struct contracts_hour {
    uint16_t receipts;
    uint8_t declared;
    uint8_t not_declared;
    int32_t cents;
} contracts_hour;

typedef struct contracts_cover {
    contracts_hour hours[CONTRACTS_HOURS];
    int64_t turnover_per_staff_hour_cents;
    uint32_t declared_staff_minutes;
    uint8_t fail_hour[CONTRACTS_COVER_RULES];
    uint8_t fails;
    uint8_t incomplete;
    uint8_t passes;
    uint8_t reserved[6];
} contracts_cover;

typedef struct contracts_night_cover {
    int32_t night;
    uint8_t clock_change;
    uint8_t reserved[3];
    contracts_cover registers[CONTRACTS_REGISTERS];
} contracts_night_cover;

typedef struct contracts_staffing {
    uint8_t declared[CONTRACTS_REGISTERS][CONTRACTS_HOURS];
    uint8_t not_declared[CONTRACTS_REGISTERS][CONTRACTS_HOURS];
    uint32_t declared_minutes[CONTRACTS_REGISTERS];
} contracts_staffing;

typedef struct contracts_verdict {
    uint8_t fail_hour[CONTRACTS_COVER_RULES];
    uint8_t reserved[5];
    int64_t per_staff_hour_cents;
} contracts_verdict;

_Static_assert(sizeof(contracts_book) == CONTRACTS_BOOK_BYTES, "the contracts selector is 281,824 bytes");
_Static_assert(offsetof(contracts_book, staging_month) == 281792, "contracts_book has no implicit padding");
_Static_assert(sizeof(contracts_state) == sizeof(contracts_book), "one selector, one state");
_Static_assert(sizeof(contracts_finding) == 24, "a finding is 24 bytes");
_Static_assert(sizeof(contracts_cover) == 216, "contracts_cover has no implicit padding");
_Static_assert(sizeof(contracts_night_cover) == 440, "contracts_night_cover has no implicit padding");
_Static_assert(CONTRACTS_ROLES_CAP == STAFF_POSITIONS_MAX, "a role per position");
_Static_assert(CONTRACTS_CAP == STAFF_CONTRACTS_MAX, "the contracts of the catalog");

extern const ev_module contracts_module;

bool contracts_day_ok(int32_t day);
bool contracts_month_ok(int32_t month_day);
uint32_t contracts_used(const contracts_book *book);
const staff_contract *contracts_get(const contracts_book *book, uint16_t contract);
size_t contracts_list(const contracts_book *book, const staff_contract **out, size_t cap);
const staff_contract *contracts_of(const contracts_book *book, uint32_t person, int32_t day);
bool contracts_declared(const contracts_book *book, uint32_t person, int32_t day);
uint8_t contracts_role_of(const contracts_book *book, uint8_t position);
const staff_approval *contracts_approval_of(const contracts_book *book, int32_t month_day);
int32_t contracts_approved_on(const contracts_book *book, int32_t month_day);
size_t contracts_approved_rows(const contracts_book *book, int32_t month_day, const contracts_rows_page *page);

bool contracts_public_holiday(int32_t day);
bool contracts_shift_minutes(int64_t start_utc, int64_t end_utc, uint8_t break_minutes, contracts_minutes *out);
int32_t contracts_norm_minutes(const staff_contract *contract, int32_t from_day, int32_t to_day);
bool contracts_period(const staff_contract *contract, int32_t day, contracts_range *out);

bool contracts_world_ok(const contracts_world *world);
bool contracts_fingerprint(const contracts_world *world, int32_t month_day, contracts_print *out);
size_t contracts_findings(const contracts_world *world, const contracts_range *range, contracts_found *found);
void contracts_walk_all(const contracts_walk *walk);
bool contracts_finding_before(const contracts_finding *left, const contracts_finding *right);
bool contracts_blocking(uint8_t rule);

void contracts_staff_night(const contracts_world *world, int32_t night, contracts_staffing *out);
void contracts_judge(const contracts_staffing *staffing, const venue_money_night *figures, uint8_t reg,
                     contracts_verdict *out);
bool contracts_verdict_fails(const contracts_verdict *verdict);
bool contracts_coverage(const contracts_world *world, const venue_money_money *money, int32_t night,
                        contracts_night_cover *out);

#endif
