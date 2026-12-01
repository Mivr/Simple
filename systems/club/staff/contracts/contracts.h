#ifndef CONTRACTS_H
#define CONTRACTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/people/people/people.h"
#include "systems/club/staff/shifts/shifts.h"

enum {
    CONTRACTS_CAP = 64,
    CONTRACTS_ROLES_CAP = SHIFTS_POSITIONS_CAP,
    CONTRACTS_APPROVALS_CAP = 240,
    CONTRACTS_ROWS_CAP = 8192,
    CONTRACTS_STAGING_CAP = 256,
    CONTRACTS_PLANNED_ROWS = 2,
    CONTRACTS_REFERENCE_MONTHS_MAX = 4,
    CONTRACTS_PART_TIME_MINUTES_MIN = 60,
    CONTRACTS_PART_TIME_MINUTES_MAX = 479,
    CONTRACTS_FULL_TIME_MINUTES = 480,
    CONTRACTS_BREAK_MINUTES_MAX = 60,
    CONTRACTS_BREAK_AFTER_MINUTES = 360,
    CONTRACTS_SHIFT_MAX_MINUTES = 1440,
    CONTRACTS_LOAD_RECEIPTS_PER_HOUR = 45,
    CONTRACTS_TURNOVER_PER_HOUR_CENTS = 30000,
    CONTRACTS_COVER_MINUTES = 30,
    CONTRACTS_HOURS = 24,
    CONTRACTS_REGISTERS = 2,
    CONTRACTS_COVER_RULES = 3,
    CONTRACTS_NO_HOUR = 255,
    CONTRACTS_WATCH_NIGHTS = 14,
    CONTRACTS_SCHEDULE_WARN_DAY = 25,
    CONTRACTS_DAY_MIN = 10957,
    CONTRACTS_DAY_MAX = 47481,
    CONTRACTS_MAX_EMIT = 1,
    CONTRACTS_RAISE_PER_TICK = 1,
    CONTRACTS_WATCH_READ_SLICES = 6,
    CONTRACTS_TYPE_VERSION = 1,
    CONTRACTS_SLICE = CLUB_SLICE_STAFF + 1
};

enum {
    CONTRACTS_PUT = CLUB_BASE_STAFF + CLUB_COMMANDS_AT + 0x10,
    CONTRACTS_PUT_ROLE,
    CONTRACTS_APPROVE,
    CONTRACTS_PUT_PLANNED,
    CONTRACTS_CONTRACT_SET = CLUB_BASE_STAFF + CLUB_FACTS_AT + 0x10,
    CONTRACTS_ROLE_SET,
    CONTRACTS_APPROVED,
    CONTRACTS_REJECTED,
    CONTRACTS_PLANNED_SET
};

typedef enum {
    CONTRACTS_PART_TIME = 1,
    CONTRACTS_FULL_TIME = 2,
    CONTRACTS_OWNER = 3,
    CONTRACTS_CIVIL = 4
} contracts_kind_t;

enum { CONTRACTS_NIGHT_WORKER = 1 };

typedef enum { CONTRACTS_ROLE_NONE = 0, CONTRACTS_ROLE_BAR = 1, CONTRACTS_ROLE_DOOR = 2 } contracts_role_kind_t;

typedef enum {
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
} contracts_rule_t;

typedef enum { CONTRACTS_COVER_BAR = 0, CONTRACTS_COVER_DOOR = 1 } contracts_cover_register_t;

typedef enum {
    CONTRACTS_COVER_PRESENCE = 0,
    CONTRACTS_COVER_LOAD = 1,
    CONTRACTS_COVER_TURNOVER = 2
} contracts_cover_rule_t;

typedef enum {
    CONTRACTS_REJECT_BAD_FIELD = 1,
    CONTRACTS_REJECT_BAD_DATE = 2,
    CONTRACTS_REJECT_UNKNOWN = 3,
    CONTRACTS_REJECT_OVERLAP = 4,
    CONTRACTS_REJECT_FIXED = 5,
    CONTRACTS_REJECT_FULL = 6,
    CONTRACTS_REJECT_STAGING = 7
} contracts_reject_t;

typedef struct {
    uint16_t contract;
    uint8_t kind;
    uint8_t reference_months;
    uint32_t person;
    int32_t start_day;
    int32_t end_day;
    uint16_t daily_minutes;
    uint8_t break_minutes;
    uint8_t flags;
    int32_t register_day;
    int32_t medical_day;
    int32_t period_start_day;
    uint8_t position;
    uint8_t reserved[39];
} contracts_contract_t;

typedef struct {
    uint8_t position;
    uint8_t role;
    uint8_t reserved[6];
} contracts_role_t;

typedef struct {
    int32_t month_day;
    uint32_t person;
    int64_t decided_utc;
    uint32_t shifts;
    uint32_t minutes;
    uint64_t hash;
    uint8_t late;
    uint8_t reserved[7];
} contracts_approval_t;

typedef struct {
    int64_t start_utc;
    int64_t end_utc;
    uint32_t person;
    uint8_t position;
    uint8_t slot;
    uint16_t reserved;
    uint32_t event_first;
    uint32_t reserved2;
} contracts_row_t;

typedef struct {
    int32_t month_day;
    uint16_t index;
    uint8_t count;
    uint8_t reserved;
    contracts_row_t rows[CONTRACTS_PLANNED_ROWS];
} contracts_planned_t;

typedef struct {
    uint32_t id;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t person;
    uint32_t reserved2;
} contracts_rejected_t;

typedef struct {
    contracts_contract_t contracts[CONTRACTS_CAP];
    contracts_role_t roles[CONTRACTS_ROLES_CAP];
    contracts_approval_t approvals[CONTRACTS_APPROVALS_CAP];
    contracts_row_t approved_rows[CONTRACTS_ROWS_CAP];
    contracts_row_t staging[CONTRACTS_STAGING_CAP];
    int32_t staging_month;
    uint32_t n_staged;
    uint32_t n_contracts;
    uint32_t n_approvals;
    uint32_t n_approved_rows;
    uint32_t n_rejected;
    uint32_t approvals_made;
    uint32_t reserved[5];
} contracts_slice_t;

typedef struct {
    int32_t worked;
    int32_t night;
    int32_t converted;
    int32_t reserved;
} contracts_minutes_t;

typedef struct {
    uint32_t shifts;
    uint32_t minutes;
    uint64_t hash;
} contracts_fingerprint_t;

typedef struct {
    int32_t night;
    uint32_t person;
    uint8_t rule;
    uint8_t reserved[3];
    int32_t value;
    uint32_t event_first;
    uint8_t position;
    uint8_t slot;
    uint16_t reserved2;
} contracts_finding_t;

typedef struct {
    uint16_t receipts;
    uint8_t declared;
    uint8_t not_declared;
    int32_t cents;
} contracts_hour_t;

typedef struct {
    contracts_hour_t hours[CONTRACTS_HOURS];
    int64_t turnover_per_staff_hour_cents;
    uint32_t declared_staff_minutes;
    uint8_t fail_hour[CONTRACTS_COVER_RULES];
    uint8_t fails;
    uint8_t incomplete;
    uint8_t ok;
    uint8_t reserved[6];
} contracts_cover_t;

typedef struct {
    int32_t night;
    uint8_t clock_change;
    uint8_t reserved[3];
    contracts_cover_t registers[CONTRACTS_REGISTERS];
} contracts_coverage_t;

_Static_assert(sizeof(contracts_contract_t) == 72, "the contract payloads are 72 bytes");
_Static_assert(offsetof(contracts_contract_t, kind) == 2, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, reference_months) == 3, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, person) == 4, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, start_day) == 8, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, end_day) == 12, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, daily_minutes) == 16, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, break_minutes) == 18, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, flags) == 19, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, register_day) == 20, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, medical_day) == 24, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, period_start_day) == 28, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, position) == 32, "contracts_contract_t has no implicit padding");
_Static_assert(offsetof(contracts_contract_t, reserved) == 33, "contracts_contract_t has no implicit padding");
_Static_assert(sizeof(contracts_role_t) == 8, "the role payloads are 8 bytes");
_Static_assert(offsetof(contracts_role_t, reserved) == 2, "contracts_role_t has no implicit padding");
_Static_assert(sizeof(contracts_approval_t) == 40, "the approval payloads are 40 bytes");
_Static_assert(offsetof(contracts_approval_t, person) == 4, "contracts_approval_t has no implicit padding");
_Static_assert(offsetof(contracts_approval_t, decided_utc) == 8, "contracts_approval_t has no implicit padding");
_Static_assert(offsetof(contracts_approval_t, shifts) == 16, "contracts_approval_t has no implicit padding");
_Static_assert(offsetof(contracts_approval_t, minutes) == 20, "contracts_approval_t has no implicit padding");
_Static_assert(offsetof(contracts_approval_t, hash) == 24, "contracts_approval_t has no implicit padding");
_Static_assert(offsetof(contracts_approval_t, late) == 32, "contracts_approval_t has no implicit padding");
_Static_assert(offsetof(contracts_approval_t, reserved) == 33, "contracts_approval_t has no implicit padding");
_Static_assert(sizeof(contracts_row_t) == 32, "a schedule row is 32 bytes");
_Static_assert(offsetof(contracts_row_t, end_utc) == 8, "contracts_row_t has no implicit padding");
_Static_assert(offsetof(contracts_row_t, person) == 16, "contracts_row_t has no implicit padding");
_Static_assert(offsetof(contracts_row_t, position) == 20, "contracts_row_t has no implicit padding");
_Static_assert(offsetof(contracts_row_t, slot) == 21, "contracts_row_t has no implicit padding");
_Static_assert(offsetof(contracts_row_t, reserved) == 22, "contracts_row_t has no implicit padding");
_Static_assert(offsetof(contracts_row_t, event_first) == 24, "contracts_row_t has no implicit padding");
_Static_assert(offsetof(contracts_row_t, reserved2) == 28, "contracts_row_t has no implicit padding");
_Static_assert(sizeof(contracts_planned_t) == 72, "the planned payloads are 72 bytes");
_Static_assert(offsetof(contracts_planned_t, index) == 4, "contracts_planned_t has no implicit padding");
_Static_assert(offsetof(contracts_planned_t, count) == 6, "contracts_planned_t has no implicit padding");
_Static_assert(offsetof(contracts_planned_t, reserved) == 7, "contracts_planned_t has no implicit padding");
_Static_assert(offsetof(contracts_planned_t, rows) == 8, "contracts_planned_t has no implicit padding");
_Static_assert(sizeof(contracts_rejected_t) == 16, "CONTRACTS_REJECTED payload is 16 bytes");
_Static_assert(offsetof(contracts_rejected_t, command) == 4, "contracts_rejected_t has no implicit padding");
_Static_assert(offsetof(contracts_rejected_t, reason) == 6, "contracts_rejected_t has no implicit padding");
_Static_assert(offsetof(contracts_rejected_t, reserved) == 7, "contracts_rejected_t has no implicit padding");
_Static_assert(offsetof(contracts_rejected_t, person) == 8, "contracts_rejected_t has no implicit padding");
_Static_assert(offsetof(contracts_rejected_t, reserved2) == 12, "contracts_rejected_t has no implicit padding");
_Static_assert(offsetof(contracts_slice_t, roles) == 4608, "contracts_slice_t has no implicit padding");
_Static_assert(offsetof(contracts_slice_t, approvals) == 4864, "contracts_slice_t has no implicit padding");
_Static_assert(offsetof(contracts_slice_t, approved_rows) == 14464, "contracts_slice_t has no implicit padding");
_Static_assert(offsetof(contracts_slice_t, staging) == 276608, "contracts_slice_t has no implicit padding");
_Static_assert(offsetof(contracts_slice_t, staging_month) == 284800, "contracts_slice_t has no implicit padding");
_Static_assert(sizeof(contracts_slice_t) == 284848, "the contracts slice is 284,848 bytes");
_Static_assert(sizeof(contracts_minutes_t) == 16, "contracts_minutes_t has no implicit padding");
_Static_assert(sizeof(contracts_fingerprint_t) == 16, "contracts_fingerprint_t has no implicit padding");
_Static_assert(sizeof(contracts_finding_t) == 24, "a finding is 24 bytes");
_Static_assert(offsetof(contracts_finding_t, rule) == 8, "contracts_finding_t has no implicit padding");
_Static_assert(offsetof(contracts_finding_t, value) == 12, "contracts_finding_t has no implicit padding");
_Static_assert(offsetof(contracts_finding_t, event_first) == 16, "contracts_finding_t has no implicit padding");
_Static_assert(offsetof(contracts_finding_t, position) == 20, "contracts_finding_t has no implicit padding");
_Static_assert(offsetof(contracts_finding_t, slot) == 21, "contracts_finding_t has no implicit padding");
_Static_assert(offsetof(contracts_finding_t, reserved2) == 22, "contracts_finding_t has no implicit padding");
_Static_assert(sizeof(contracts_hour_t) == 8, "an hour bucket is 8 bytes");
_Static_assert(sizeof(contracts_cover_t) == 216, "contracts_cover_t has no implicit padding");
_Static_assert(offsetof(contracts_cover_t, turnover_per_staff_hour_cents) == 192, "contracts_cover_t has no padding");
_Static_assert(offsetof(contracts_cover_t, fail_hour) == 204, "contracts_cover_t has no implicit padding");
_Static_assert(offsetof(contracts_cover_t, reserved) == 210, "contracts_cover_t has no implicit padding");
_Static_assert(sizeof(contracts_coverage_t) == 440, "contracts_coverage_t has no implicit padding");
_Static_assert(offsetof(contracts_coverage_t, registers) == 8, "contracts_coverage_t has no implicit padding");
_Static_assert(CONTRACTS_PUT == 0x0610, "contracts commands are 0x0610..0x0613");
_Static_assert(CONTRACTS_PUT_PLANNED == 0x0613, "contracts commands are 0x0610..0x0613");
_Static_assert(CONTRACTS_CONTRACT_SET == 0x0650, "contracts facts are 0x0650..0x0654");
_Static_assert(CONTRACTS_PLANNED_SET == 0x0654, "contracts facts are 0x0650..0x0654");
_Static_assert(CONTRACTS_SLICE == 21, "CONTRACTS_SLICE is CLUB_SLICE_STAFF + 1");

extern const ev_type_t contracts_types[];
extern const size_t contracts_n_types;
extern const club_module_t contracts_module;

void contracts_fold(void *slice, const ev_t *event);
void contracts_react(const void *const *slices, const ev_t *event, rx_emit_t *out);
void contracts_watch(const void *const *slices, const ev_t *event, rx_emit_t *out);

bool contracts_public_holiday(int32_t day);
bool contracts_shift_minutes(int64_t start_utc, int64_t end_utc, uint8_t break_minutes, contracts_minutes_t *out);
int32_t contracts_norm_minutes(const contracts_contract_t *contract, int32_t from_day, int32_t to_day);
bool contracts_period(const contracts_contract_t *contract, int32_t day, int32_t *from_day, int32_t *to_day);

const contracts_contract_t *contracts_get(const contracts_slice_t *slice, uint16_t contract);
size_t contracts_list(const contracts_slice_t *slice, const contracts_contract_t **out, size_t cap);
const contracts_contract_t *contracts_of(const contracts_slice_t *slice, uint32_t person, int32_t day);
bool contracts_declared(const contracts_slice_t *slice, uint32_t person, int32_t day);
uint8_t contracts_role(const contracts_slice_t *slice, uint8_t position);
const contracts_approval_t *contracts_approval(const contracts_slice_t *slice, int32_t month_day);
size_t contracts_approved_rows(const contracts_slice_t *slice, int32_t month_day, size_t skip,
                               const contracts_row_t **out, size_t cap);
bool contracts_fingerprint(const contracts_slice_t *slice, const shifts_slice_t *shifts, const cal_slice_t *cal,
                           int32_t month_day, contracts_fingerprint_t *out);
size_t contracts_findings(const contracts_slice_t *slice, const shifts_slice_t *shifts, const cal_slice_t *cal,
                          const people_slice_t *people, int32_t from_day, int32_t to_day, contracts_finding_t *out,
                          size_t cap, size_t *matched);
bool contracts_coverage(const contracts_slice_t *slice, const shifts_slice_t *shifts, const cal_slice_t *cal,
                        const sales_slice_t *sales, const fiscal_slice_t *fiscal, int32_t night,
                        contracts_coverage_t *out);
#endif
