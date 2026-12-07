#ifndef SYSTEMS_VENUE_STAFF_SHIFTS_TESTS_SHIFTS_FUZZ_H
#define SYSTEMS_VENUE_STAFF_SHIFTS_TESTS_SHIFTS_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/staff/shifts/tests/shifts_bench.h"
#include "systems/venue/staff/shifts/tests/shifts_direct.h"

enum { FUZZ_OP_BYTES = 16, FUZZ_PAYLOAD_CAP = 512, FUZZ_EVENTS = 4, FUZZ_SERIES = 4, FUZZ_REQUESTS = 3 };

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t len;
} fuzz_record;

extern _Alignas(8) unsigned char shifts_fuzz_payload[FUZZ_PAYLOAD_CAP];

void fuzz_require(bool holds);
void fuzz_outputs_of_kit(void);
void fuzz_outputs_of_sink(const direct_sink *sink);
bool fuzz_folded(void);
uint32_t fuzz_out_count(void);
uint16_t fuzz_out_kind(uint32_t index);
const unsigned char *fuzz_out_payload(uint32_t index);
int64_t fuzz_time(uint8_t selector, uint64_t raw);
uint64_t fuzz_u64(const uint8_t *bytes);
void fuzz_event_id(uint8_t index, uint8_t identity[STAFF_ID_BYTES]);
fuzz_record fuzz_fold_record(const uint8_t *seed);
fuzz_record fuzz_step_record(const uint8_t *seed);
bool fuzz_name_valid(const char *name);
void fuzz_setup_calendar(const uint8_t *seed);
void fuzz_check_roster(const shifts_roster *roster);
void fuzz_check_reads(const shifts_roster *roster, const uint8_t *seed);
void fuzz_check_request(const shifts_roster *before, uint16_t kind, const unsigned char *payload);
void fuzz_check_tick(const shifts_roster *before, int64_t time_us);

#endif
