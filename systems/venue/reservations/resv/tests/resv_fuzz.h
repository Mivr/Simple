#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_TESTS_RESV_FUZZ_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_TESTS_RESV_FUZZ_H

#include <stdint.h>

#include "systems/venue/reservations/resv/tests/resv_bench.h"

enum { FUZZ_OP_BYTES = 16, FUZZ_IDS = 8, FUZZ_CHANGES = 8, FUZZ_PAYLOAD_CAP = 2048, FUZZ_FOLD_KINDS = 10, FUZZ_STEP_KINDS = 6 };

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t len;
} fuzz_record;

extern _Alignas(8) unsigned char resv_fuzz_payload[FUZZ_PAYLOAD_CAP];
extern const uint32_t fuzz_changes[FUZZ_CHANGES];

void resv_fuzz_id(uint8_t index, uint8_t identity[16]);
uint8_t fuzz_id_index(const uint8_t identity[16]);
uint8_t fuzz_change_index(uint32_t change);
int64_t resv_fuzz_time(uint8_t selector, uint64_t raw);
uint64_t resv_fuzz_u64(const uint8_t *bytes);
fuzz_record resv_fuzz_fold_record(const uint8_t *seed);
fuzz_record resv_fuzz_step_record(const uint8_t *seed);

#endif
