#ifndef SYSTEMS_VENUE_STAFF_ASK_LABOUR_TESTS_ASK_LABOUR_FUZZ_H
#define SYSTEMS_VENUE_STAFF_ASK_LABOUR_TESTS_ASK_LABOUR_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

enum { MODEL_JSON_CAP = 512, MODEL_EXPECT_CAP = 512, MODEL_PICKS = 8 };

typedef struct fuzz_sending {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint8_t flags;
    uint8_t reserved[3];
    int64_t time_us;
} fuzz_sending;

typedef struct fuzz_delivered {
    uint32_t count;
    uint16_t kind;
    uint16_t reserved;
    const unsigned char *payload;
    uint32_t bytes;
    uint32_t spare;
} fuzz_delivered;

typedef struct model_call {
    uint16_t tool;
    uint8_t picks[MODEL_PICKS];
    bool stray;
    int64_t time_us;
    int32_t today;
} model_call;

typedef struct model_expect {
    bool exact;
    uint16_t kind;
    uint32_t bytes;
    unsigned char payload[MODEL_EXPECT_CAP];
} model_expect;

void labour_fuzz_require(bool holds);
void labour_fuzz_prepare(const uint8_t *data);
bool labour_fuzz_deliver(const call_request *call, const fuzz_sending *send, fuzz_delivered *seen);
void fuzz_keep_people(void);
const contracts_book *fuzz_book(void);

int32_t model_days(int32_t year, int32_t month, int32_t day);
int32_t ask_labour_model_month_first(int32_t day);
int32_t model_month_next(int32_t month_first);
void model_moment(uint8_t pick, int64_t *time_us, int32_t *today);
void labour_model_choose(model_call *call, const uint8_t *data);
uint32_t labour_model_json(const model_call *call, char *json, uint32_t cap);
void labour_model_expect_of(const model_call *call, const call_request *prefix, model_expect *want);
void ask_labour_model_text(model_expect *want, const call_request *prefix, bool report, const char *text);
const char *model_month_text(uint8_t pick);
const char *model_day_text(uint8_t pick);
const char *model_person_text(uint8_t pick);
const char *model_offset_text(uint8_t pick);
int32_t model_month_value(uint8_t pick);
bool model_month_wrong(uint8_t pick);
int64_t model_person_value(uint8_t pick);
int64_t model_offset_value(uint8_t pick);
const char *model_position_text(uint8_t pick);
const char *model_cover_text(uint8_t which, uint8_t pick);
int32_t model_cover_value(uint8_t which, uint8_t pick);
bool model_cover_wrong(uint8_t which, uint8_t pick);
const char *model_role_text(uint8_t pick);
const char *model_part_text(uint8_t pick);

#endif
