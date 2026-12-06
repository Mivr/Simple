#ifndef LIB_VIEW_ARGS_ARGS_H
#define LIB_VIEW_ARGS_ARGS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

enum { ARGS_SHOWN_MAX = 64, ARGS_PREFIXED_MAX = 127 };

typedef enum args_echo {
    ARGS_ECHO_NONE = 0,
    ARGS_ECHO_RAW,
    ARGS_ECHO_MARK_CUT,
    ARGS_ECHO_KEEP_CONTROL,
    ARGS_ECHO_QUESTION,
    ARGS_ECHO_SPACE_DASH
} args_echo;

typedef enum args_rc { ARGS_GIVEN = 0, ARGS_ABSENT, ARGS_FAILED } args_rc;

typedef struct args_keys {
    const char *const *names;
    uint8_t count;
    uint8_t echo;
    uint8_t reserved[6];
    const char *before;
    const char *after;
} args_keys;

typedef struct args_field {
    const char *name;
    const char *missing;
    const char *wrong;
    const char *bad;
    int64_t low;
    int64_t high;
} args_field;

typedef struct args_reader {
    const json_value_t *root;
    core_arena_t *arena;
    core_buf_t *text;
    int32_t today;
    bool failed;
    uint8_t reserved[3];
} args_reader;

bool args_open(args_reader *reader, core_arena_t *arena, core_str_t tail, core_buf_t *text);
bool args_known(args_reader *reader, const args_keys *keys);
bool args_known_in(args_reader *reader, const json_value_t *object, const args_keys *keys, core_str_t prefix);
const json_value_t *args_value(const args_reader *reader, const char *name);
args_rc args_presence(args_reader *reader, const args_field *field, const json_value_t **value);
args_rc args_bool(args_reader *reader, const args_field *field, bool *value);
args_rc args_u64(args_reader *reader, const args_field *field, uint64_t *value);
args_rc args_i64(args_reader *reader, const args_field *field, int64_t *value);
args_rc args_string(args_reader *reader, const args_field *field, core_str_t *value);
void args_fail(args_reader *reader, const char *text);
void args_fail_named(args_reader *reader, const char *name, const char *rest);
void args_put_shown(core_buf_t *text, core_str_t value, uint8_t echo);
bool args_failing(const args_reader *reader);

#endif
