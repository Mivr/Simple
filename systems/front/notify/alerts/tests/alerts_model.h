#ifndef SYSTEMS_FRONT_NOTIFY_ALERTS_TESTS_ALERTS_MODEL_H
#define SYSTEMS_FRONT_NOTIFY_ALERTS_TESTS_ALERTS_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum { MODEL_OUTPUTS = 4, MODEL_BYTES = 400, MODEL_NOTE = 160, MODEL_TITLE = 32 };

typedef struct model_record {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[MODEL_BYTES];
} model_record;

typedef struct model_output {
    uint32_t count;
    model_record record[MODEL_OUTPUTS];
} model_output;

typedef struct model_entry {
    uint16_t kind;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    char title[MODEL_TITLE];
    uint8_t title_bytes;
    int32_t night;
    int64_t amount;
    uint8_t state;
    uint32_t done_by;
    int64_t raised;
    int64_t done_at;
    char note[MODEL_NOTE];
    uint16_t note_bytes;
} model_entry;

typedef struct model_list {
    model_entry entry[NOTIFY_CAP];
    uint32_t count;
    uint32_t open;
    uint32_t rejected;
    uint32_t refused;
    uint32_t ignored;
    uint32_t note_used;
    uint32_t touched;
} model_list;

typedef struct model_raise_in {
    const notify_raise *raise;
    const char *title;
    uint32_t title_bytes;
} model_raise_in;

typedef struct model_mark_in {
    const notify_mark_done *mark;
    const char *note;
    uint32_t note_bytes;
} model_mark_in;

void alerts_model_clear(model_list *list);
void alerts_model_raise(const model_list *list, const model_raise_in *input, model_output *out);
void alerts_model_mark(const model_list *list, const model_mark_in *input, model_output *out);
void alerts_model_fold(model_list *list, const model_record *record, int64_t time_us);
bool alerts_model_same(const model_list *list, const alerts_list *actual);

#endif
