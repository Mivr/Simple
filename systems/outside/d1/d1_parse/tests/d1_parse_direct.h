#ifndef SYSTEMS_OUTSIDE_D1_D1_PARSE_TESTS_D1_PARSE_DIRECT_H
#define SYSTEMS_OUTSIDE_D1_D1_PARSE_TESTS_D1_PARSE_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

bool d1_parse_direct_open(void);
void direct_forget(void);
void direct_blob(core_str_t body, const unsigned char hash[OUTCALL_HASH_BYTES]);
uint64_t d1_parse_direct_fold(uint16_t kind, const void *payload, uint32_t length);
bool direct_step(uint16_t kind, const void *payload, uint32_t length);
uint32_t d1_parse_direct_count(uint16_t kind);
uint32_t d1_parse_direct_total(void);
uint32_t direct_most_windows(void);
const unsigned char *direct_record(uint16_t kind, uint32_t nth, uint32_t *length, uint64_t *seq);
bool direct_result(outcall_result *result);
const d1_parse_walk *direct_walk(void);
const d1_parse_brands *direct_brands(void);
uint64_t d1_parse_direct_go(uint16_t operation, const void *arg);
bool direct_answer_blob(core_str_t body);
bool direct_answer_inline(uint16_t status, core_str_t body);
const unsigned char *direct_at(uint32_t index, uint16_t *kind, uint32_t *length);
outcall_answered direct_answered_of(void);
bool d1_parse_direct_answered(const outcall_answered *answered, core_str_t body);
void direct_refuse_at(uint32_t nth);
bool direct_tick(void);
uint8_t direct_walk_call(uint16_t operation, const void *arg, core_str_t body, void *done);
uint32_t direct_ticks(void);

#endif
