#ifndef LIB_MOD_SIGNIN_TESTS_SIGNIN_MODEL_H
#define LIB_MOD_SIGNIN_TESTS_SIGNIN_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/signin/signin.h"
#include "lib/mod/signin/tests/signin_bench.h"
#include "lib/rt/evcontract/evcontract.h"

typedef struct signin_model {
    signin_state state;
} signin_model;

typedef struct signin_model_answer {
    uint8_t wanted;
    bool line;
    uint8_t reserved[2];
    uint32_t suppressed;
} signin_model_answer;

void signin_model_reset(signin_model *model);
void signin_model_fold(signin_model *model, const ev_head *head, const unsigned char *payload);
signin_model_answer signin_model_answer_of(const signin_model *model, const ev_head *head,
                                           const unsigned char *payload);
bool signin_model_step(signin_model *model, uint16_t kind, const signin_bench_record *record, int64_t time_us);
bool signin_model_stored(signin_model *model, uint16_t kind, const signin_bench_record *record, int64_t time_us);
bool signin_model_started(signin_model *model, uint64_t starts, int64_t time_us);
bool signin_model_woke(signin_model *model, uint16_t kind, const signin_bench_record *record, uint32_t before);
bool signin_model_due(signin_model *model);

#endif
