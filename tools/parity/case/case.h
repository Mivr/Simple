#ifndef TOOLS_PARITY_CASE_CASE_H
#define TOOLS_PARITY_CASE_CASE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    CASE_BYTES = 1048576,
    CASE_STEPS = 4096,
    CASE_ID_MAX = 64,
    CASE_NAME_MAX = 64,
    CASE_TOKEN_NAME_MAX = 512,
    CASE_PATH_MAX = 255,
    CASE_CAPTURES = 64,
    CASE_CAPTURE_NAME_MAX = 32,
    CASE_CAPTURE_VALUE_MAX = 256,
    CASE_TICKS_MAX = 86400,
    CASE_STATUS_MIN = 100,
    CASE_STATUS_MAX = 599
};

static const int64_t CASE_TIME_MAX = 253402300799;

typedef enum case_rc { CASE_OK = 0, CASE_E_ARG, CASE_E_TOO_LARGE, CASE_E_INVALID } case_rc;

typedef enum case_kind {
    CASE_CALL = 1,
    CASE_TICKS = 2,
    CASE_ANSWER = 3,
    CASE_CRASH = 4,
    CASE_CAPTURE = 5,
    CASE_TOOLS_LIST = 6,
    CASE_INITIALIZE = 7
} case_kind;

typedef enum case_credential { CASE_AS_NONE = 0, CASE_AS_TOKEN = 1, CASE_AS_RAW = 2 } case_credential;

typedef enum case_form { CASE_FORM_NONE = 0, CASE_FORM_ACTION = 1, CASE_FORM_OLD_TOOL = 2 } case_form;

typedef struct case_span {
    uint32_t offset;
    uint32_t len;
} case_span;

typedef struct case_call {
    uint8_t credential;
    uint8_t form;
    uint8_t reserved[2];
    case_span who;
    case_span family;
    case_span action;
    case_span tool;
    case_span arguments;
} case_call;

typedef struct case_answer {
    uint32_t status;
    case_span service;
    case_span operation;
    case_span body;
} case_answer;

typedef struct case_capture {
    uint32_t slot;
    case_span before;
    case_span after;
} case_capture;

typedef struct case_step {
    uint32_t kind;
    uint32_t line;
    int64_t time;
    uint32_t ticks;
    uint32_t reserved;
    case_call call;
    case_answer answer;
    case_capture capture;
} case_step;

typedef struct case_file {
    uint32_t step_count;
    uint32_t capture_count;
    uint32_t text_len;
    uint32_t reserved;
    case_span case_id;
    case_span capture_name[CASE_CAPTURES];
    case_step step[CASE_STEPS];
    char text[CASE_BYTES];
} case_file;

typedef struct case_values {
    uint32_t len[CASE_CAPTURES];
    char value[CASE_CAPTURES][CASE_CAPTURE_VALUE_MAX];
} case_values;

case_rc case_read(case_file *file, core_str_t bytes, core_buf_t *why);
core_str_t case_text(const case_file *file, case_span span);
void case_values_clear(case_values *values);
bool case_capture_take(const case_file *file, uint32_t step_index, core_str_t reply, case_values *values);
bool case_substitute(const case_file *file, const case_values *values, case_span span, core_buf_t *out);
void case_put_escaped(core_buf_t *out, core_str_t text);
void case_put_head(core_buf_t *out, core_str_t case_id);
void case_put_line(core_buf_t *out, uint32_t step_number, bool is_error, core_str_t text);

#endif
