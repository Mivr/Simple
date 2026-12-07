#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_TESTS_VIVA_PARSE_FUZZ_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_TESTS_VIVA_PARSE_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { MODEL_ROWS_MAX = 900, MODEL_TEXTS = 4, FUZZ_OUTPUTS = 80, FUZZ_RECORD_BYTES = 160 };

typedef struct fuzz_output {
    ev_head head;
    _Alignas(8) unsigned char payload[FUZZ_RECORD_BYTES];
} fuzz_output;

enum { MODEL_VALID, MODEL_BAD_ID, MODEL_NOT_OBJECT, MODEL_NO_WALLET, MODEL_REPEATED, MODEL_BIG_AMOUNT, MODEL_SHAPES };

enum { MODEL_ENVELOPE_GOOD, MODEL_ENVELOPE_CUT, MODEL_ENVELOPE_OBJECT, MODEL_ENVELOPES };

typedef struct model_row {
    uint8_t shape;
    uint8_t text;
    uint8_t wallet;
    int16_t cents;
    uint32_t number;
} model_row;

typedef struct model_page {
    model_row rows[MODEL_ROWS_MAX];
    uint32_t starts[MODEL_ROWS_MAX];
    uint32_t count;
    uint8_t envelope;
    bool blob;
} model_page;

typedef struct model_result {
    uint8_t outcome;
    uint32_t commands;
    uint32_t put_count;
    viva_done done;
    bank_wallet_txn puts[MODEL_ROWS_MAX];
} model_result;

void viva_parse_fuzz_require(bool holds);
core_str_t model_page_body(model_page *page);
void model_page_expect(const model_page *page, model_result *expected);

void viva_parse_model_fold(viva_parse_walk *walk, uint16_t kind, const void *payload, uint64_t seq);
bool model_claims(const viva_parse_walk *walk, uint64_t go_seq, uint16_t *operation);
bool viva_parse_model_refusal(const viva_parse_walk *walk, uint64_t origin_seq, viva_pull_again *again);
uint8_t model_driver_outcome(uint8_t outcome);
void fuzz_state_case(const uint8_t *data, size_t size);

void host_reset(void);
viva_parse_walk *host_walk(void);
void host_set_blob(const unsigned char *hash, core_str_t body);
void host_fold(uint16_t kind, const void *payload, uint32_t len);
void host_deliver(uint16_t kind, const unsigned char *payload, uint32_t length, uint32_t tail_bytes);
void host_follow(uint32_t index);
uint32_t host_outputs(void);
const fuzz_output *host_output_at(uint32_t index);

#endif
