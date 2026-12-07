#ifndef SYSTEMS_VENUE_STAFF_ASSIGN_TESTS_ASSIGN_FUZZ_H
#define SYSTEMS_VENUE_STAFF_ASSIGN_TESTS_ASSIGN_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/staff/assign/tests/assign_bench.h"
#include "systems/venue/staff/assign/tests/assign_direct.h"

enum { FUZZ_OP_BYTES = 16, FUZZ_PAYLOAD_CAP = 512, FUZZ_EVENTS = 4, FUZZ_NOTE_MAX = 60 };

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t len;
    uint32_t fixed_bytes;
} fuzz_record;

typedef struct fuzz_expect {
    uint8_t reason;
    uint8_t position;
    uint8_t slot;
    uint32_t person;
    uint8_t outcome;
    bool row_emitted;
    bool dropped;
    staff_shift_row row;
    uint8_t note_outcome;
    uint8_t note_reason;
    bool note_emitted;
    bool answers;
    bool place_free;
} fuzz_expect;

extern _Alignas(8) unsigned char fuzz_payload[FUZZ_PAYLOAD_CAP];

void assign_fuzz_require(bool holds);
void assign_fuzz_outputs_of_kit(void);
void assign_fuzz_outputs_of_sink(const direct_sink *sink);
uint32_t assign_fuzz_out_count(void);
uint16_t assign_fuzz_out_kind(uint32_t index);
const unsigned char *assign_fuzz_out_payload(uint32_t index);
uint64_t assign_fuzz_u64(const uint8_t *bytes);
void assign_fuzz_event_id(uint8_t index, uint8_t identity[STAFF_ID_BYTES]);
fuzz_record assign_fuzz_fold_record(const uint8_t *seed);
fuzz_record fuzz_request_record(const uint8_t *seed);
void fuzz_setup(const uint8_t *seed);

fuzz_expect fuzz_model(const shifts_roster *before, const fuzz_record *record);
void fuzz_check(const shifts_roster *before, const fuzz_record *record, bool folded);

#endif
