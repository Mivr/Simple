#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_TESTS_ICASH_PARSE_RECEIPTS_FUZZ_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_TESTS_ICASH_PARSE_RECEIPTS_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

enum { FUZZ_PAYLOAD_BYTES = 192, FUZZ_BODY_BYTES = 65536, FUZZ_OUTPUTS = 200, FUZZ_RECORD_BYTES = 160 };

typedef struct fuzz_record {
    const unsigned char *payload;
    uint32_t length;
    uint32_t tail_bytes;
    int64_t time_us;
    uint64_t seq;
} fuzz_record;

typedef struct fuzz_output {
    ev_head head;
    _Alignas(8) unsigned char payload[FUZZ_RECORD_BYTES];
} fuzz_output;

typedef struct fuzz_states {
    const icash_parse_receipts_receipts *receipts;
    const icash_parse_receipts_tills *tills;
} fuzz_states;

void fuzz_abort_unless(bool holds);
void fuzz_set_body(const unsigned char *hash, const unsigned char *body, uint32_t length);
bool receipts_fuzz_host_deliver(const fuzz_states *states, uint16_t kind, const fuzz_record *record, bool stored);
uint32_t receipts_fuzz_outputs(void);
const fuzz_output *fuzz_output_at(uint32_t index);
const fuzz_output *receipts_fuzz_wake(void);

void receipts_model_fold(icash_parse_receipts_receipts *state, uint16_t kind, const unsigned char *payload, uint64_t seq);
uint32_t receipts_model_need(const icash_parse_receipts_receipts *state);
bool model_answer_holds(const icash_parse_receipts_receipts *state, const outcall_answered *answered);
bool model_tick_holds(const icash_parse_receipts_receipts *state);
bool model_slice_holds(const icash_parse_receipts_receipts *state, const icash_parse_slice *slice);
bool model_refusal_holds(const icash_parse_receipts_receipts *state, const ev_step_refused *refused, uint16_t system);

uint32_t fuzz_document(const uint8_t *data, uint32_t size, unsigned char *body, uint32_t room);
uint32_t fuzz_page(const uint8_t *data, uint32_t size, uint16_t operation, unsigned char *body);

#endif
