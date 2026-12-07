#ifndef SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_FUZZ_H
#define SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_FUZZ_H

#include <stddef.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/tests/requests_model.h"

enum { FUZZ_SENT_BYTES = 4700, FUZZ_STORE_BYTES = 96 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t place;
    uint32_t mix;
} reader;

typedef struct fuzz_message {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const unsigned char *tail;
    uint32_t tail_bytes;
    int64_t time_us;
    _Alignas(8) unsigned char store[FUZZ_STORE_BYTES];
} fuzz_message;

uint8_t fuzz_byte(reader *input);
uint32_t requests_fuzz_u32(reader *input);
int64_t requests_fuzz_time(reader *input);
uint32_t requests_fuzz_text(reader *input, unsigned char *out, uint32_t limit);
uint32_t fuzz_pick_request(reader *input, uint32_t count);
uint8_t fuzz_status(reader *input);
uint32_t fuzz_pick_person(reader *input);
uint32_t fuzz_declared(reader *input, uint32_t actual);
void fuzz_prelude(reader *input, uint32_t counts[3], uint64_t pools[2]);
void fuzz_stored(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message);
void fuzz_request(reader *input, const model_state *model, unsigned char *buffer, fuzz_message *message);

#endif
