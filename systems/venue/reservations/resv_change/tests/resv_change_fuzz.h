#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_CHANGE_TESTS_RESV_CHANGE_FUZZ_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_CHANGE_TESTS_RESV_CHANGE_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"

enum { FUZZ_OP_BYTES = 16, FUZZ_IDS = 8, FUZZ_CHANGES = 8, FUZZ_PAYLOAD_CAP = 2048, FUZZ_FOLD_KINDS = 7, FUZZ_EVENTS = 6 };

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t len;
} fuzz_record;

typedef struct fuzz_ask {
    uint16_t kind;
    uint8_t resv[16];
    uint8_t event[16];
    char table[16];
    char lang[2];
    uint8_t party;
    uint8_t fields;
    uint16_t arrival;
    uint16_t lengths[RESV_TEXT_FIELDS];
    const unsigned char *tail;
    int64_t time_us;
    bool call_holds;
} fuzz_ask;

typedef struct fuzz_decision {
    uint8_t reason;
    uint8_t field;
    uint32_t forget;
    uint32_t change;
    uint8_t table[16];
} fuzz_decision;

extern _Alignas(8) unsigned char resv_change_fuzz_payload[FUZZ_PAYLOAD_CAP];
extern const uint32_t resv_change_fuzz_changes[FUZZ_CHANGES];

void fuzz_id(uint8_t index, uint8_t identity[16]);
int64_t resv_change_fuzz_time(uint8_t selector, uint64_t raw);
uint64_t resv_change_fuzz_u64(const uint8_t *bytes);
fuzz_record resv_change_fuzz_fold_record(const uint8_t *seed);
fuzz_record resv_change_fuzz_step_record(const uint8_t *seed, fuzz_ask *ask);
fuzz_decision fuzz_decide(const fuzz_ask *ask, const resv_book *book, const venue_calendar_calendar *calendar);

#endif
