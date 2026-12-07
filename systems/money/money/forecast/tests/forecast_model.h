#ifndef SYSTEMS_MONEY_MONEY_FORECAST_TESTS_FORECAST_MODEL_H
#define SYSTEMS_MONEY_MONEY_FORECAST_TESTS_FORECAST_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/forecast/forecast.h"

enum { MODEL_RECORDS = 3, MODEL_RECORD_BYTES = 96 };

typedef struct model_record {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[MODEL_RECORD_BYTES];
} model_record;

typedef struct model_output {
    model_record record[MODEL_RECORDS];
    uint32_t count;
} model_output;

typedef struct model_request {
    const money_forecast_put *put;
    int64_t time_us;
} model_request;

bool forecast_model_call_holds(const call_request *call);
void model_fold_set(forecast_nights *state, const forecast_record *record, int64_t time_us);
void model_fold_cleared(forecast_nights *state, int32_t night);
void model_fold_rejected(forecast_nights *state);
void forecast_model_put(const forecast_nights *state, const model_request *request, model_output *output);
void model_fold_output(forecast_nights *state, const model_output *output, int64_t time_us);

#endif
