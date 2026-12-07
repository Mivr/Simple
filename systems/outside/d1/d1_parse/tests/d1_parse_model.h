#ifndef SYSTEMS_OUTSIDE_D1_D1_PARSE_TESTS_D1_PARSE_MODEL_H
#define SYSTEMS_OUTSIDE_D1_D1_PARSE_TESTS_D1_PARSE_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/d1/catalog/d1_catalog.h"

enum {
    MODEL_ROWS_MAX = 900,
    MODEL_RECORDS_MAX = 2 * MODEL_ROWS_MAX + 2,
    MODEL_FIXED_MAX = 48,
    MODEL_TAIL_MAX = 64,
    MODEL_SLICE = 63,
    MODEL_SLICES = 13,
    MODEL_LIMIT = 200
};

enum { MODEL_VALID, MODEL_BAD_ID, MODEL_NAME_NUMBER, MODEL_NO_NAME, MODEL_NOT_OBJECT };

enum { MODEL_ENVELOPE_GOOD, MODEL_ENVELOPE_FAILED, MODEL_ENVELOPE_CUT };

typedef struct model_row {
    uint8_t shape;
    uint8_t name;
    uint16_t number;
} model_row;

typedef struct model_page {
    uint16_t count;
    uint8_t envelope;
    bool blob;
    d1_arg_page arg;
    model_row rows[MODEL_ROWS_MAX];
} model_page;

typedef struct model_record {
    uint16_t kind;
    uint8_t fixed_bytes;
    uint8_t tail_bytes;
    uint8_t fixed[MODEL_FIXED_MAX];
    char tail[MODEL_TAIL_MAX];
} model_record;

typedef struct model_result {
    uint8_t outcome;
    uint32_t commands;
    uint8_t done[D1_DONE_BYTES];
    uint32_t record_count;
    model_record records[MODEL_RECORDS_MAX];
} model_result;

extern const char *const model_names[4];
extern const char model_prefix[];

void model_id_text(uint16_t number, char text[37]);
void model_ident_of(uint16_t number, uint8_t ident[16]);
void fuzz_raw_case(const uint8_t *data, size_t size);
void fuzz_resv_case(const uint8_t *data, size_t size);
void model_series(const model_page *page, model_result *result);

#endif
