#ifndef PEOPLETOOL_SRC_IMPL_H
#define PEOPLETOOL_SRC_IMPL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/people/peopletool/peopletool.h"

enum {
    PEOPLETOOL_TEXT_BUDGET = 24000,
    PEOPLETOOL_FACTS_CAP = PEOPLE_MAX_EMIT,
    PEOPLETOOL_ID_DIGITS = 3,
    PEOPLETOOL_LINE_BYTES = 7 + PEOPLETOOL_ID_DIGITS + 2 + PEOPLE_NAME_BYTES + 8 + PEOPLE_EMAIL_BYTES + 9 + 1,
    PEOPLETOOL_HEAD_BYTES = 64
};

_Static_assert(PEOPLE_CAP < 1000, "a person id has at most PEOPLETOOL_ID_DIGITS digits");
_Static_assert(PEOPLETOOL_HEAD_BYTES + PEOPLE_CAP * PEOPLETOOL_LINE_BYTES <= PEOPLETOOL_TEXT_BUDGET,
               "the longest list of people fits the text budget, so list_people never cuts its output");

typedef struct {
    const club_env_t *env;
    const people_slice_t *slice;
    core_buf_t *text;
    bool *is_error;
} peopletool_call_t;

typedef struct {
    const char *const *names;
    size_t n_names;
    const char *unknown;
} peopletool_keys_t;

typedef struct {
    bool given;
    core_str_t value;
} peopletool_value_t;

typedef enum {
    PEOPLETOOL_UNCHANGED = 0,
    PEOPLETOOL_CHANGED,
    PEOPLETOOL_REFUSED,
    PEOPLETOOL_NOT_RECORDED
} peopletool_outcome_t;

typedef struct {
    peopletool_outcome_t outcome;
    uint32_t added;
    people_rejected_t rejected;
} peopletool_result_t;

bool peopletool_open(peopletool_call_t *call, void *ctx, const json_value_t *args, const peopletool_keys_t *keys,
                     core_buf_t *text, bool *is_error);
bool peopletool_fail(const peopletool_call_t *call, const char *message);
bool peopletool_finish(const peopletool_call_t *call);

bool peopletool_read_name(const peopletool_call_t *call, const json_value_t *args, bool required,
                          peopletool_value_t *name);
bool peopletool_read_email(const peopletool_call_t *call, const json_value_t *args, peopletool_value_t *email);
bool peopletool_read_person(const peopletool_call_t *call, const json_value_t *args, uint32_t *person);
bool peopletool_read_include_removed(const peopletool_call_t *call, const json_value_t *args, bool *include_removed);

peopletool_result_t peopletool_unchanged(void);
peopletool_result_t peopletool_not_recorded(void);
peopletool_result_t peopletool_submit(const peopletool_call_t *call, const ev_t *command);

void peopletool_put(core_buf_t *text, const char *literal);
void peopletool_put_person(const peopletool_call_t *call, uint32_t person);
void peopletool_put_refusal(const peopletool_call_t *call, const people_rejected_t *rejected, core_str_t email);
void peopletool_put_list(const peopletool_call_t *call, bool include_removed);
void peopletool_put_unrecorded(const peopletool_call_t *call);

bool peopletool_list_people(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool peopletool_add_person(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool peopletool_update_person(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool peopletool_remove_person(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
#endif
