#ifndef SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_FUZZ_H
#define SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_FUZZ_H

#include <stddef.h>
#include <stdint.h>

#include "systems/venue/staff/labourwatch/tests/labourwatch_direct.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_model.h"

enum { FUZZ_STORED_MAX = 12 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

uint8_t labourwatch_fuzz_byte(fuzz_reader *input);
uint32_t labourwatch_fuzz_u32(fuzz_reader *input);
uint64_t labourwatch_fuzz_u64(fuzz_reader *input);
int64_t fuzz_time_us(fuzz_reader *input);
uint16_t labourwatch_fuzz_kind(fuzz_reader *input);
void labourwatch_fuzz_subject(fuzz_reader *input, uint16_t *kind, uint8_t subject[NOTIFY_SUBJECT_BYTES]);
uint64_t fuzz_seq(fuzz_reader *input);
void fuzz_fold_input(fuzz_reader *input, model_fold_input *fold);
void fuzz_fill_raised(fuzz_reader *input, labourwatch_raises *raises);

bool fuzz_world_build(void);
void fuzz_world_subject(uint8_t choice, uint16_t *kind, uint8_t subject[NOTIFY_SUBJECT_BYTES]);

#endif
