#ifndef SYSTEMS_VENUE_STAFF_CONTRACTS_TESTS_CONTRACTS_BENCH_H
#define SYSTEMS_VENUE_STAFF_CONTRACTS_TESTS_CONTRACTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    BENCH_SYSTEM = 1,
    BENCH_SLOT = 4,
    BENCH_BAR = 1,
    BENCH_DOOR = 2,
    BENCH_DJ = 3,
    BENCH_ANA = 1,
    BENCH_BEN = 2,
    BENCH_CAI = 3,
    BENCH_DIA = 4,
    BENCH_EVA = 5,
    BENCH_HOUR = 3600,
    BENCH_DAY = 86400,
    BENCH_FINDINGS_CAP = 64,
    BENCH_PART_DAILY = 240,
    BENCH_BREAK = 30,
    BENCH_DECIDER = 1,
    BENCH_NOTHING = 200,
    BENCH_ACCEPTED = 201
};

static const int64_t BENCH_NOW = 1830000000;

typedef struct bench_shift_spec {
    unsigned event;
    const char *night;
    int start_hour;
    int start_minute;
    int minutes;
    uint8_t position;
    uint32_t person;
    bool fixed;
} bench_shift_spec;

typedef struct bench_output {
    uint16_t kind;
    uint32_t len;
    int64_t time_us;
    unsigned char bytes[320];
} bench_output;

typedef struct bench_payload {
    const void *fixed;
    uint32_t fixed_bytes;
    const void *tail;
    uint32_t tail_bytes;
} bench_payload;

typedef struct bench_place {
    uint8_t position;
    uint8_t slot;
} bench_place;

typedef struct bench_hour_slot {
    uint8_t lane;
    uint8_t hour;
} bench_hour_slot;

typedef struct bench_approval {
    staff_approve request;
    const staff_schedule_row *rows;
    int64_t decided_s;
    bool time_unknown;
} bench_approval;

bool contracts_bench_open(void);
bool contracts_bench_reset(void);
bool bench_scene(void);
evtest_kit *contracts_bench_kit(void);
const contracts_book *contracts_bench_book(void);
contracts_book *bench_book_to_change(void);
shifts_reader contracts_bench_reader(void);
contracts_world contracts_bench_world(void);
venue_money_money *bench_money_to_change(void);
int64_t contracts_bench_seconds(int64_t seconds);

int32_t contracts_bench_day(const char *text);
int32_t contracts_bench_month(const char *text);
int64_t bench_at(const char *day, int hour, int minute);

bool contracts_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
bool contracts_bench_fold_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
bool bench_fold_into(contracts_book *state, uint16_t kind, const void *payload, uint32_t bytes);
void bench_set_stored_time(int64_t time_us);
uint32_t contracts_bench_logged(void);
bool bench_replay_into(contracts_book *state, bool twice);
bool bench_fold_planned(const staff_planned *planned, const staff_schedule_row *rows);
bool bench_shift(const bench_shift_spec *spec);
bool bench_shift_at(unsigned event, int64_t start_utc, int64_t end_utc, const bench_shift_spec *who);
bool contracts_bench_commit_calendar(void);
bool bench_commit_people(void);
void contracts_bench_event_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number);

call_request contracts_bench_call(uint16_t tool);
staff_put_contract bench_request_of(const staff_contract *contract);
evtest_rc bench_send_put(const staff_contract *contract);
evtest_rc bench_send_role(uint8_t position, uint8_t role);
evtest_rc bench_send_approve(const bench_approval *approval);
bool contracts_bench_put(const staff_contract *contract);
bool contracts_bench_role(uint8_t position, uint8_t role);
uint8_t contracts_bench_verdict(evtest_rc sent_ok);
uint8_t bench_put_verdict(const staff_contract *contract);
uint8_t bench_role_verdict(uint8_t position, uint8_t role);

staff_contract bench_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes);
staff_contract bench_summarised(uint32_t person, const char *start_day, const char *period_month);
size_t bench_findings(const char *from_day, const char *to_day, contracts_finding *out);
size_t bench_count_rule(const contracts_finding *found, size_t count, uint8_t rule);
const contracts_finding *bench_rule(const contracts_finding *found, size_t count, uint8_t rule);

staff_schedule_row contracts_bench_row(int64_t start_utc, int32_t minutes, uint32_t person, bench_place place);
bench_approval bench_approval_of(int32_t month_day, const staff_schedule_row *rows, uint16_t count);
int32_t bench_month_after(int count);
uint8_t bench_approve_many(int32_t month_day, uint16_t count);
uint64_t bench_hash(const staff_schedule_row *rows, uint16_t count);
uint8_t bench_late_of(int32_t month_day, int64_t decided_s);
uint8_t bench_stage_and_approve(int32_t month_day, const staff_schedule_row *rows, uint16_t count, int64_t decided_s);

bool contracts_bench_receipts(int32_t night, bench_hour_slot cell, uint32_t count, int32_t cents_each);
bool bench_unmirrored_device(uint8_t reg, int32_t from_day);

void bench_set_direct(bool direct);
void bench_set_fast(bool fast);
void bench_clear_book(void);
evtest_rc bench_send_full(uint16_t kind, const bench_payload *payload, int64_t time_us);
uint32_t bench_output_count(void);
const bench_output *contracts_bench_output_at(uint32_t index);
uint32_t contracts_bench_count(void);
uint16_t contracts_bench_kind(uint32_t index);
staff_answered_records contracts_bench_answered(uint32_t index);
staff_contract_refusal contracts_bench_refusal(uint32_t index);
staff_contract bench_contract_at(uint32_t index);
staff_approval bench_approved_at(uint32_t index);
staff_planned bench_planned_at(uint32_t index);
uint8_t contracts_bench_outcome(void);
uint8_t contracts_bench_reason(void);

#endif
