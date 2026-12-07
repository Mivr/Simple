#ifndef SYSTEMS_VENUE_STAFF_ASK_SHIFTS_TESTS_ASK_SHIFTS_MODEL_H
#define SYSTEMS_VENUE_STAFF_ASK_SHIFTS_TESTS_ASK_SHIFTS_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { MODEL_JSON_CAP = 2048, MODEL_TEXT_CAP = 4096, MODEL_LINES_MAX = 3, MODEL_PAYLOAD_CAP = 4300 };

typedef enum {
    MEMBER_EVENT = 0,
    MEMBER_DATE,
    MEMBER_FROM,
    MEMBER_TO,
    MEMBER_PERSON,
    MEMBER_OFFSET,
    MEMBER_POSITION,
    MEMBER_SLOT,
    MEMBER_START,
    MEMBER_END,
    MEMBER_PAY,
    MEMBER_NOTE,
    MEMBER_SERIES,
    MEMBER_SHIFTS,
    MEMBER_ID,
    MEMBER_NAME,
    MEMBER_COUNT
} model_member;

typedef struct model_line {
    const char *name;
    int64_t count;
    int64_t start;
    int64_t end;
    bool counted;
    bool started;
    bool ended;
    bool extra_key;
} model_line;

typedef struct model_pick {
    const char *json;
    const char *text;
    const char *lookup;
    const char *ident;
    int64_t number;
    const model_line *lines;
    uint8_t line_count;
    bool null_value;
} model_pick;

typedef struct model_call {
    uint16_t tool;
    bool unknown;
    bool reversed;
    uint32_t person;
    const model_pick *chosen[MEMBER_COUNT];
} model_call;

typedef struct model_expect {
    uint16_t kind;
    uint32_t bytes;
    unsigned char payload[MODEL_PAYLOAD_CAP];
} model_expect;

typedef struct model_run {
    const model_call *call;
    shifts_reader reader;
    const call_request *prefix;
    model_expect *want;
    char text[MODEL_TEXT_CAP];
    size_t text_bytes;
    bool failed;
} model_run;

const char *model_member_name(model_member member);
const char *model_tool_after(uint16_t tool);
void model_choose(model_call *call, uint16_t tool, const uint8_t *selectors, uint8_t shape);
uint32_t model_json(const model_call *call, char *json, size_t capacity);
void model_expect_of(const model_call *call, const shifts_reader *reader, const call_request *prefix,
                     model_expect *want);

bool model_given(const model_run *run, model_member member);
const model_pick *model_pick_of(const model_run *run, model_member member);
void model_fail(model_run *run, const char *text);
void model_fail_join(model_run *run, const char *before, const char *middle, const char *after);
bool model_format(model_run *run, model_member member);
bool ask_shifts_model_uuid(const char *text, uint8_t identity[STAFF_ID_BYTES]);
void ask_shifts_model_answer(model_run *run, const staff_answered_shifts *answered);
void model_refuse(model_run *run);
bool model_event(model_run *run, shifts_event *event);
bool model_position(model_run *run, bool required, uint8_t *position);
bool ask_shifts_model_person(model_run *run, bool required, uint32_t *person);
bool model_offset(model_run *run, uint32_t *offset);
void model_who(model_run *run, char *out, size_t capacity, uint32_t person);
void model_position_name(model_run *run, char *out, size_t capacity, uint8_t position);

void model_shift_tool(model_run *run);
void model_defaults_tool(model_run *run);
void model_set_position(model_run *run);

#endif
