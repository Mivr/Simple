#ifndef ALERTTOOL_SRC_INTERNAL_H
#define ALERTTOOL_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/notify/alerttool/alerttool.h"

enum {
    ALERTTOOL_ARG_NAME_SHOWN = 64,
    ALERTTOOL_CENTS_PER_EURO = 100,
    ALERTTOOL_FIRST_DATE_DAY = 10957,
    ALERTTOOL_LAST_DATE_DAY = 47481,
    ALERTTOOL_NO_UPPER_DAY = INT32_MAX
};

typedef enum { ALERTTOOL_ARG_ABSENT, ALERTTOOL_ARG_GIVEN, ALERTTOOL_ARG_BAD } alerttool_arg_t;

typedef enum { ALERTTOOL_ANSWERED, ALERTTOOL_REFUSED, ALERTTOOL_NO_FACT, ALERTTOOL_NOT_RECORDED } alerttool_outcome_t;

typedef struct {
    alerttool_outcome_t outcome;
    uint8_t reason;
} alerttool_result_t;

typedef struct {
    const char *one;
    const char *many;
} alerttool_noun_t;

alerttool_ctx_t *alerttool_bound(void *ctx);
void alerttool_put_not_available(core_buf_t *text);

void alerttool_put(core_buf_t *text, const char *literal);
void alerttool_put_str(core_buf_t *text, core_str_t value);
void alerttool_put_u64(core_buf_t *text, uint64_t value);
void alerttool_put_line(core_buf_t *text, const char *line);
bool alerttool_fail(core_buf_t *text, const char *message);
void alerttool_put_count(core_buf_t *text, uint64_t count, alerttool_noun_t noun);
void alerttool_put_cents(core_buf_t *text, int64_t cents);
void alerttool_put_date(core_buf_t *text, int64_t day);
void alerttool_put_time(core_buf_t *text, int64_t utc);
void alerttool_put_person(core_buf_t *text, const alerttool_ctx_t *ctx, uint32_t person);
void alerttool_put_arg_name(core_buf_t *text, core_str_t name);

bool alerttool_args_object(const json_value_t *args, core_buf_t *text);
bool alerttool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text);
const json_value_t *alerttool_arg(const json_value_t *args, const char *name);
bool alerttool_whole_number(const json_value_t *value, uint32_t max, uint32_t *out);
alerttool_arg_t alerttool_arg_date(const json_value_t *args, const char *name, int32_t *day, core_buf_t *text);
alerttool_arg_t alerttool_arg_note(const json_value_t *args, core_str_t *note, core_buf_t *text);

void alerttool_put_subject(core_buf_t *text, const notify_record_t *record);
void alerttool_put_notification(core_buf_t *text, const alerttool_ctx_t *ctx, uint32_t notification);
void alerttool_put_open_left(core_buf_t *text, const alerttool_ctx_t *ctx);

alerttool_result_t alerttool_submit(alerttool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                    uint16_t expected);
bool alerttool_send_note(alerttool_ctx_t *ctx, uint32_t notification, core_str_t note);

bool alerttool_list_notifications(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool alerttool_mark_notification_done(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
#endif
