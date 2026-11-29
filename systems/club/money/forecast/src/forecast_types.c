#include "systems/club/money/forecast/src/forecast_internal.h"

const ev_type_t forecast_types[] = {
    {FORECAST_PUT, FORECAST_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(forecast_t), "forecast.put"},
    {FORECAST_DROP, FORECAST_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(forecast_night_id_t), "forecast.drop"},
    {FORECAST_SET, FORECAST_TYPE_VERSION, EV_DURABLE, 0, sizeof(forecast_t), "forecast.set"},
    {FORECAST_CLEARED, FORECAST_TYPE_VERSION, EV_DURABLE, 0, sizeof(forecast_night_id_t), "forecast.cleared"},
    {FORECAST_REJECTED, FORECAST_TYPE_VERSION, EV_DURABLE, 0, sizeof(forecast_rejected_t), "forecast.rejected"},
};

const size_t forecast_n_types = sizeof(forecast_types) / sizeof(forecast_types[0]);

_Static_assert(sizeof(forecast_types) / sizeof(forecast_types[0]) == 5, "two commands and three facts");

const ev_type_t *forecast_row(uint16_t type) {
    size_t row;
    for (row = 0; row < sizeof forecast_types / sizeof forecast_types[0]; row++) {
        if (forecast_types[row].id == type) return &forecast_types[row];
    }
    return NULL;
}

static const uint16_t forecast_facts[] = {FORECAST_SET, FORECAST_CLEARED, FORECAST_REJECTED};

static const uint16_t forecast_commands[] = {FORECAST_PUT, FORECAST_DROP};

static const uint8_t forecast_reads[] = {FORECAST_SLICE};

static const club_fold_t forecast_folds[] = {
    {FORECAST_SLICE, sizeof(forecast_slice_t), forecast_fold, forecast_facts,
     sizeof forecast_facts / sizeof forecast_facts[0], "forecast"},
};

static const club_reactor_t forecast_reactors[] = {
    {forecast_react, forecast_commands, sizeof forecast_commands / sizeof forecast_commands[0], forecast_reads,
     sizeof forecast_reads, forecast_facts, sizeof forecast_facts / sizeof forecast_facts[0], 1, CLUB_RANK_DOMAIN,
     "forecast"},
};

const club_module_t forecast_module = {
    "forecast", forecast_types, sizeof forecast_types / sizeof forecast_types[0], forecast_folds, 1,
    forecast_reactors, 1,
};
