#ifndef CONTRACTS_SRC_INTERNAL_H
#define CONTRACTS_SRC_INTERNAL_H

#include "systems/club/staff/contracts/contracts.h"

enum {
    CONTRACTS_VALID = 0,
    CONTRACTS_MINUTE_S = 60,
    CONTRACTS_HOUR_S = 3600,
    CONTRACTS_HALF_HOUR_S = 1800,
    CONTRACTS_DAY_S = 86400,
    CONTRACTS_WEEK_DAYS = 7,
    CONTRACTS_WORK_DAYS = 5,
    CONTRACTS_REST_MINUTES = 720,
    CONTRACTS_SUMMARISED_SHIFT_MAX = 720,
    CONTRACTS_WEEKLY_REST_SUMMARISED = 2160,
    CONTRACTS_WEEKLY_REST_PLAIN = 2880,
    CONTRACTS_SUMMARISED_WEEK_MAX = 3360,
    CONTRACTS_LOOKBACK_DAYS = 8,
    CONTRACTS_PERIOD_LOOKBACK_DAYS = 130
};

typedef struct {
    int64_t start_utc;
    int64_t end_utc;
    uint32_t person;
    uint32_t event_first;
    int32_t night;
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint8_t event[CLUB_ID_BYTES];
} contracts_item_t;

typedef struct {
    const shifts_slice_t *shifts;
    const cal_slice_t *cal;
} contracts_source_t;

typedef void (*contracts_visit_t)(void *context, const contracts_finding_t *finding);

typedef struct {
    const contracts_slice_t *slice;
    contracts_source_t source;
    int32_t from_day;
    int32_t to_day;
    bool blocking_only;
    contracts_visit_t visit;
    void *context;
} contracts_walk_t;

typedef struct {
    uint8_t declared[CONTRACTS_REGISTERS][CONTRACTS_HOURS];
    uint8_t not_declared[CONTRACTS_REGISTERS][CONTRACTS_HOURS];
    uint32_t declared_minutes[CONTRACTS_REGISTERS];
} contracts_staffing_t;

typedef struct {
    uint8_t fail_hour[CONTRACTS_COVER_RULES];
    uint8_t reserved[5];
    int64_t per_staff_hour_cents;
} contracts_verdict_t;

const ev_type_t *contracts_row_type(uint16_t type_id);
bool contracts_all_zero(const void *bytes, size_t count);
bool contracts_day_ok(int32_t day);
bool contracts_month_ok(int32_t month_day);
bool contracts_employed_kind(uint8_t kind);
bool contracts_declared_kind(uint8_t kind);
bool contracts_blocking(uint8_t rule);
bool contracts_summarised_on(const contracts_contract_t *contract, int32_t day);
int32_t contracts_last_day(const contracts_contract_t *contract);
bool contracts_covers(const contracts_contract_t *contract, int32_t day);
uint32_t contracts_used(const contracts_slice_t *slice);
uint32_t contracts_approvals_used(const contracts_slice_t *slice);
bool contracts_ever_declared(const contracts_slice_t *slice, uint32_t person);

int32_t contracts_civil_day(int32_t year, int32_t month, int32_t day_of_month);
void contracts_civil_of(int32_t day, int32_t *year, int32_t *month, int32_t *day_of_month);

uint8_t contracts_contract_problem(const contracts_contract_t *contract);
uint8_t contracts_contract_date_problem(const contracts_contract_t *contract);
bool contracts_overlaps(const contracts_slice_t *slice, const contracts_contract_t *contract, uint16_t *other);
uint8_t contracts_planned_problem(const contracts_planned_t *planned);
uint8_t contracts_staging_problem(const contracts_slice_t *slice, const contracts_planned_t *planned);
uint8_t contracts_approval_problem(const contracts_approval_t *approval);
bool contracts_late(int32_t month_day, int64_t decided_utc);

bool contracts_row_before(const contracts_row_t *left, const contracts_row_t *right);
uint64_t contracts_hash_start(void);
uint64_t contracts_hash_row(uint64_t hash, const contracts_row_t *row);
uint64_t contracts_staged_hash(const contracts_slice_t *slice);
uint32_t contracts_month_offset(const contracts_slice_t *slice, uint32_t approval);
uint32_t contracts_approval_at(const contracts_slice_t *slice, int32_t month_day);

void contracts_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);
void contracts_refuse(rx_emit_t *out, const ev_t *command, uint32_t subject_id, uint32_t person,
                      uint8_t reason);
void contracts_react_contract(const void *const *slices, const ev_t *command, rx_emit_t *out);
void contracts_react_role(const void *const *slices, const ev_t *command, rx_emit_t *out);
void contracts_react_planned(const void *const *slices, const ev_t *command, rx_emit_t *out);
void contracts_react_approve(const contracts_slice_t *slice, const ev_t *command, rx_emit_t *out);
void contracts_fold_approved(contracts_slice_t *slice, const ev_t *event);
void contracts_fold_planned(contracts_slice_t *slice, const ev_t *event);
void contracts_count_rejected(contracts_slice_t *slice);

uint32_t contracts_next_person(const shifts_slice_t *shifts, uint32_t after);
bool contracts_next_shift(const contracts_source_t *source, uint32_t person, const contracts_item_t *after,
                          int64_t from_utc, int64_t to_utc, contracts_item_t *out);
bool contracts_item_minutes(const contracts_slice_t *slice, const contracts_item_t *item, contracts_minutes_t *out);
void contracts_row_of_item(const contracts_item_t *item, contracts_row_t *out);

void contracts_finding_of(const contracts_item_t *item, uint8_t rule, int32_t value, contracts_finding_t *out);
void contracts_report(const contracts_walk_t *walk, const contracts_finding_t *finding);
void contracts_walk_shifts(const contracts_walk_t *walk, uint32_t person);
void contracts_walk_weeks(const contracts_walk_t *walk, uint32_t person);
void contracts_walk_periods(const contracts_walk_t *walk);
void contracts_walk_months(const contracts_walk_t *walk);
void contracts_walk(const contracts_walk_t *walk);
bool contracts_finding_before(const contracts_finding_t *left, const contracts_finding_t *right);

void contracts_staffing(const contracts_slice_t *slice, const contracts_source_t *source, int32_t night,
                        contracts_staffing_t *out);
void contracts_judge(const contracts_staffing_t *staffing, const sales_night_t *sales, uint8_t reg,
                     contracts_verdict_t *out);
bool contracts_verdict_fails(const contracts_verdict_t *verdict);
#endif
