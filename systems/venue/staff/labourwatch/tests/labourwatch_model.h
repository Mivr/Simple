#ifndef SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_MODEL_H
#define SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/labourwatch/tests/labourwatch_direct.h"

enum { MODEL_TITLE_MAX = 32, MODEL_FINDINGS_CAP = 512 };

typedef enum model_record { MODEL_RAISE = 0, MODEL_OPENED = 1, MODEL_REJECTED = 2, MODEL_REFUSED = 3 } model_record;

typedef struct model_world {
    const contracts_book *book;
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_money_money *money;
    const labourwatch_raises *raises;
    uint16_t system;
} model_world;

typedef struct model_raise {
    bool raised;
    uint16_t kind;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    int32_t night;
    char title[MODEL_TITLE_MAX];
    uint32_t title_bytes;
} model_raise;

typedef struct model_fold_input {
    model_record record;
    uint16_t kind;
    uint64_t seq;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
} model_fold_input;

void model_fold(labourwatch_raises *raises, const model_fold_input *input);
model_raise model_tick(const model_world *world, int64_t time_us);
model_raise model_refusal(const model_world *world, const ev_step_refused *refusal);

#endif
