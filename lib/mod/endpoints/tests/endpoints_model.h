#ifndef LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_MODEL_H
#define LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/endpoints/tests/endpoints_bench.h"

enum { MODEL_TEXTS = 5, MODEL_POOL_BYTES = 4194304 };

typedef struct model_text {
    uint32_t offset;
    uint32_t bytes;
} model_text;

typedef struct model_row {
    model_text texts[MODEL_TEXTS];
    uint64_t stamp;
    call_address address;
    uint16_t row;
    uint16_t order;
    uint8_t hash[DECLARE_HASH_BYTES];
    uint8_t accepted;
    uint8_t annotations;
    uint8_t has_directory;
    uint8_t verbs;
    uint8_t serve;
    uint8_t reserved[3];
} model_row;

typedef struct endpoints_model {
    model_row tools[ENDPOINTS_TOOLS_MAX];
    model_row families[ENDPOINTS_FAMILIES_MAX];
    model_row actions[ENDPOINTS_ACTIONS_MAX];
    model_row server;
    model_row endpoints[ENDPOINTS_ROWS_MAX];
    call_address own;
    uint16_t tool_count;
    uint16_t ignored;
    uint32_t generation;
    uint32_t pool_used;
    uint64_t stamp;
} endpoints_model;

extern endpoints_model model_table;
extern char model_pool[MODEL_POOL_BYTES];

void endpoints_model_reset(call_address own);
uint8_t model_take(const bench_record *record, uint32_t tail_bytes, bool *answered);
void model_render(endpoints_state *state);
bool model_matches(const endpoints_state *state);
model_row *model_slot(uint8_t row_kind, uint16_t slot);
uint16_t model_cap(uint8_t row_kind);
uint8_t endpoints_model_count(uint8_t row_kind);
core_str_t model_text_of(model_text text);
uint32_t endpoints_model_run(const model_row *row);
uint32_t model_list_share(uint8_t row_kind, const model_row *row);

#endif
