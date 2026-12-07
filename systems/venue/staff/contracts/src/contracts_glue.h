#ifndef SYSTEMS_VENUE_STAFF_CONTRACTS_SRC_CONTRACTS_GLUE_H
#define SYSTEMS_VENUE_STAFF_CONTRACTS_SRC_CONTRACTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/contracts/contracts.h"

enum {
    CONTRACTS_VALID = 0,
    CONTRACTS_MICROSECONDS = 1000000,
    CONTRACTS_MINUTE_S = 60,
    CONTRACTS_HOUR_S = 3600,
    CONTRACTS_HALF_HOUR_S = 1800,
    CONTRACTS_DAY_S = 86400,
    CONTRACTS_WEEK_DAYS = 7,
    CONTRACTS_WORK_DAYS = 5, CONTRACTS_PEEK = 4,
    CONTRACTS_REST_MINUTES = 720,
    CONTRACTS_SUMMARISED_SHIFT_MAX = 720,
    CONTRACTS_WEEKLY_REST_SUMMARISED = 2160,
    CONTRACTS_WEEKLY_REST_PLAIN = 2880,
    CONTRACTS_SUMMARISED_WEEK_MAX = 3360,
    CONTRACTS_LOOKBACK_DAYS = 8,
    CONTRACTS_PERIOD_LOOKBACK_DAYS = 130,
    CONTRACTS_REFERENCE_MONTHS_MAX = STAFF_REFERENCE_MONTHS_MAX
};

typedef struct contracts_item {
    int64_t start_utc;
    int64_t end_utc;
    uint32_t person;
    uint32_t event_first;
    int32_t night;
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint8_t event[STAFF_ID_BYTES];
} contracts_item;

typedef struct contracts_pick {
    const contracts_world *world;
    uint32_t person;
    int64_t from_utc;
    int64_t to_utc;
} contracts_pick;

typedef struct contracts_peek_run {
    const contracts_pick *pick;
    const contracts_item *after;
    contracts_item *result;
    int64_t low, reach;
    bool found;
} contracts_peek_run;

typedef struct contracts_scene {
    const contracts_book *book;
    const shifts_roster *roster;
    const venue_people_people *people;
} contracts_scene;

typedef struct contracts_request {
    const call_request *call;
    uint8_t command;
} contracts_request;

typedef struct contracts_result {
    uint8_t outcome;
    uint8_t reason;
    uint8_t position;
    uint8_t role;
    uint8_t late;
    uint8_t reserved;
    uint16_t contract;
    uint32_t subject;
    uint32_t person;
    int32_t month_day;
    uint32_t shifts;
    uint32_t minutes;
} contracts_result;

typedef struct contracts_approval_run {
    const staff_approve *request;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t caller;
    int64_t seconds;
} contracts_approval_run;

const contracts_book *contracts_read_book(const ev_view *view);
const shifts_roster *contracts_read_roster(const ev_view *view);
const venue_people_people *contracts_read_people(const ev_view *view);
bool contracts_open_scene(contracts_scene *scene, const ev_view *view);

bool contracts_emit_contract_set(ev_out *out, const staff_contract *event);
bool contracts_emit_role_set(ev_out *out, const staff_role *event);
bool contracts_emit_approved(ev_out *out, const staff_approval *event);
bool contracts_emit_rejected(ev_out *out, const staff_contract_refusal *event);
bool contracts_emit_answered(ev_out *out, const staff_answered_records *event);
unsigned char *contracts_emit_planned(ev_out *out, const staff_planned *event, uint32_t tail_bytes);

void contracts_on_put(const ev_view *view, const ev_head *head, const staff_put_contract *event, ev_out *out);
void contracts_on_put_role(const ev_view *view, const ev_head *head, const staff_put_role *event, ev_out *out);
void contracts_on_approve(const ev_view *view, const ev_head *head, const staff_approve *event, ev_out *out);

void contracts_book_on_contract_set(contracts_book *state, const ev_head *head, const staff_contract *event);
void contracts_book_on_role_set(contracts_book *state, const ev_head *head, const staff_role *event);
void contracts_book_on_planned_set(contracts_book *state, const ev_head *head, const staff_planned *event,
                                   ev_bytes tail);
void contracts_book_on_approved(contracts_book *state, const ev_head *head, const staff_approval *event);
void contracts_book_on_rejected(contracts_book *state, const ev_head *head, const staff_contract_refusal *event);

bool contracts_call_holds(const call_request *call);
bool contracts_bytes_zero(const void *bytes, size_t count);
void contracts_count_up(uint32_t *counter);
uint32_t contracts_approvals_used(const contracts_book *book);
bool contracts_employed_kind(uint8_t kind);
bool contracts_declared_kind(uint8_t kind);
int32_t contracts_last_day(const staff_contract *contract);
bool contracts_covers(const staff_contract *contract, int32_t day);
bool contracts_summarised_on(const staff_contract *contract, int32_t day);
bool contracts_ever_declared(const contracts_book *book, uint32_t person);
uint32_t contracts_approval_at(const contracts_book *book, int32_t month_day);
uint32_t contracts_month_offset(const contracts_book *book, uint32_t approval);

uint8_t contracts_contract_problem(const staff_contract *contract);
uint8_t contracts_contract_date_problem(const staff_contract *contract);
const staff_contract *contracts_overlaps(const contracts_book *book, const staff_contract *contract);
bool contracts_row_ok(const staff_schedule_row *row);
bool contracts_rows_ok(const staff_schedule_row *rows, uint32_t count);
bool contracts_late(int32_t month_day, int64_t seconds);
int64_t contracts_gap_s(int64_t later, int64_t earlier);
bool contracts_item_minutes(const contracts_book *book, const contracts_item *item, contracts_minutes *out);
void contracts_row_of_item(const contracts_item *item, staff_schedule_row *out);
int64_t contracts_seconds_of(int64_t time_us);

bool contracts_row_before(const staff_schedule_row *left, const staff_schedule_row *right);
uint64_t contracts_hash_start(void);
uint64_t contracts_hash_row(uint64_t hash, const staff_schedule_row *row);

int32_t contracts_civil_day(int32_t year, int32_t month, int32_t day_of_month);
void contracts_civil_of(int32_t day, int32_t *year, int32_t *month, int32_t *day_of_month);

bool contracts_refuse(ev_out *out, const contracts_request *request, const contracts_result *result);
bool contracts_answer(ev_out *out, const contracts_request *request, const contracts_result *result);
staff_contract contracts_contract_of_request(const staff_put_contract *event);

uint32_t contracts_next_person(const shifts_roster *roster, uint32_t after);
void contracts_finding_of(const contracts_item *item, uint8_t rule, int32_t value, contracts_finding *out);
void contracts_report(const contracts_walk *walk, const contracts_finding *finding);
void contracts_walk_shifts(const contracts_walk *walk, uint32_t person);
void contracts_walk_weeks(const contracts_walk *walk, uint32_t person);
void contracts_walk_periods(const contracts_walk *walk);
void contracts_walk_months(const contracts_walk *walk);
bool contracts_next_shift(const contracts_pick *pick, const contracts_item *after, contracts_item *out);
size_t contracts_peek(contracts_peek_run *run);
size_t contracts_peek_choose(contracts_peek_run *run, const shifts_person_shift *seen, size_t count);

#endif
