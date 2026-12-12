#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_TESTS_ICASH_PARSE_MENU_FUZZ_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_TESTS_ICASH_PARSE_MENU_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { FUZZ_PAYLOAD_BYTES = 192, FUZZ_BODY_BYTES = 32768, FUZZ_OUTPUTS = 200, FUZZ_RECORD_BYTES = 160 };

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

void menu_fuzz_abort_unless(bool holds);
void menu_fuzz_set_body(const unsigned char *hash, const unsigned char *body, uint32_t length);
bool menu_fuzz_host_deliver(const icash_parse_menu_menu *menu, uint16_t kind, const fuzz_record *record, bool stored);
uint32_t menu_fuzz_outputs(void);
const fuzz_output *menu_fuzz_output_at(uint32_t index);
const fuzz_output *menu_fuzz_wake(void);
uint32_t fuzz_blob_reads(void);

void menu_model_fold(icash_parse_menu_menu *state, uint16_t kind, const unsigned char *payload, uint64_t seq);
uint32_t menu_model_need(const icash_parse_menu_menu *state);
bool model_claimed(const icash_parse_menu_menu *state, uint64_t go_seq, uint16_t *operation);
bool menu_model_answer_holds(const icash_parse_menu_menu *state, const outcall_answered *answered);
bool menu_model_tick_holds(const icash_parse_menu_menu *state);
bool menu_model_slice_holds(const icash_parse_menu_menu *state, const icash_parse_slice *slice);
bool menu_model_refusal_holds(const icash_parse_menu_menu *state, const ev_step_refused *refused, uint16_t system);

uint32_t menu_fuzz_document(const uint8_t *data, uint32_t size, unsigned char *body, uint32_t room);

#endif
