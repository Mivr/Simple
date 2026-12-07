#ifndef SYSTEMS_MONEY_MONEY_LEDGER_TESTS_LEDGER_MODEL_H
#define SYSTEMS_MONEY_MONEY_LEDGER_TESTS_LEDGER_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { MODEL_VALID = 0 };

typedef struct model_output {
    uint32_t count;
    bench_record record[BENCH_RECORDS];
} model_output;

typedef struct model_run {
    const money_ledger_shared_ledger *ledger;
    int64_t seconds;
    const unsigned char *tail;
    uint32_t tail_bytes;
} model_run;

void model_handle(const money_ledger_shared_ledger *ledger, const bench_record *request, int64_t time_us,
                  model_output *output);

bool model_recorder_known(uint32_t person, int64_t seconds);
bool model_night_ok(int32_t night, int64_t seconds);
bool model_printable(const unsigned char *text, uint32_t bytes);
bool model_utf8(const unsigned char *text, uint32_t bytes);
uint32_t model_text_free(const money_ledger_shared_ledger *ledger);
const money_ledger_shared_record *ledger_model_entry(const money_ledger_shared_ledger *ledger, uint32_t entry);
int64_t model_balance(const money_ledger_shared_ledger *ledger);

uint8_t model_add_problem(const model_run *run, const money_ledger_add *add);
uint8_t model_void_problem(const model_run *run, const money_ledger_void *voiding);
uint8_t model_count_problem(const model_run *run, const money_ledger_count *count);

#endif
