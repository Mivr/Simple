#ifndef SYSTEMS_VENUE_STAFF_CONTRACTS_TESTS_CONTRACTS_FUZZ_H
#define SYSTEMS_VENUE_STAFF_CONTRACTS_TESTS_CONTRACTS_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum {
    FUZZ_OP_BYTES = 16,
    FUZZ_SETUP_BYTES = 8,
    FUZZ_PEOPLE = 5,
    FUZZ_POSITIONS = 3,
    FUZZ_FACTS_MAX = 40,
    FUZZ_FACT_BYTES = 320,
    FUZZ_CONTRACTS = 64,
    FUZZ_ROLES = 32,
    FUZZ_APPROVALS = 240,
    FUZZ_ROWS = 8192,
    FUZZ_STAGING = 256,
    FUZZ_BATCH = 8,
    FUZZ_TAIL_MAX = 8192
};

typedef struct fuzz_row {
    int64_t start;
    int64_t end;
    uint32_t person;
    uint32_t event_first;
    uint8_t position;
    uint8_t slot;
} fuzz_row;

typedef struct fuzz_contract {
    uint16_t number;
    uint8_t kind;
    uint8_t reference;
    uint32_t person;
    int32_t start;
    int32_t end;
    uint16_t daily;
    uint8_t spare_break;
    uint8_t flags;
    int32_t registered;
    int32_t medical;
    int32_t period;
    uint8_t position;
} fuzz_contract;

typedef struct fuzz_approval {
    int32_t month;
    uint32_t person;
    uint32_t shifts;
    uint32_t minutes;
    uint64_t hash;
    uint8_t late;
    int32_t day;
} fuzz_approval;

typedef struct fuzz_model {
    fuzz_contract contract[FUZZ_CONTRACTS];
    uint32_t n_contracts;
    uint8_t role[FUZZ_ROLES + 1];
    fuzz_approval approval[FUZZ_APPROVALS];
    uint32_t n_approvals;
    fuzz_row row[FUZZ_ROWS];
    uint32_t n_rows;
    fuzz_row staging[FUZZ_STAGING];
    uint32_t n_staged;
    int32_t staging_month;
    uint32_t n_rejected;
    uint32_t n_made;
} fuzz_model;

typedef struct fuzz_fact {
    uint16_t kind;
    uint32_t len;
    unsigned char bytes[FUZZ_FACT_BYTES];
} fuzz_fact;

typedef struct fuzz_tail {
    const staff_schedule_row *rows;
    uint32_t count;
} fuzz_tail;

typedef struct fuzz_expect {
    bool dropped;
    uint8_t outcome;
    uint8_t reason;
    uint32_t fact_count;
    fuzz_fact fact[FUZZ_FACTS_MAX];
    staff_answered_records answer;
} fuzz_expect;

extern fuzz_model fuzz_state;
extern fuzz_expect fuzz_wanted;

void contracts_fuzz_require(bool holds);
void fuzz_model_reset(void);
void fuzz_forget_checked(void);
void fuzz_model_fold(uint16_t kind, const unsigned char *bytes, uint32_t len, int64_t time_us);
bool fuzz_model_matches(void);
bool fuzz_month_ok(int32_t day);
bool fuzz_row_ok(const fuzz_row *row);
fuzz_row fuzz_row_of(const staff_schedule_row *row);
uint64_t fuzz_hash(const staff_schedule_row *rows, uint32_t count);

void fuzz_decide_put(const staff_put_contract *request);
void fuzz_decide_role(const staff_put_role *request);
bool fuzz_call_ok(const call_request *call);
void fuzz_decide_approve(const staff_approve *request, const fuzz_tail *tail, int64_t time_us);

int32_t fuzz_pick_day(uint8_t selector);
uint32_t contracts_fuzz_pick_person(uint8_t selector);
uint8_t fuzz_pick_position(uint8_t selector);
int64_t fuzz_pick_time(uint8_t selector);
int64_t fuzz_stored_time(uint8_t selector);
staff_put_contract fuzz_put_request(const uint8_t *seed);
staff_put_role fuzz_role_request(const uint8_t *seed);
staff_approve fuzz_approve_request(const uint8_t *seed, const fuzz_tail *tail);
uint32_t fuzz_approve_rows(const uint8_t *seed, staff_schedule_row *rows);
int64_t fuzz_approve_time(const uint8_t *seed, int32_t month_day);
uint32_t fuzz_stored_planned(const uint8_t *seed, unsigned char *bytes);
uint32_t fuzz_stored_fact(const uint8_t *seed, uint16_t *kind, unsigned char *bytes);

#endif
