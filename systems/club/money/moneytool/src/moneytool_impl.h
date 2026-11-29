#ifndef MONEYTOOL_SRC_IMPL_H
#define MONEYTOOL_SRC_IMPL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/money/moneytool/moneytool.h"

enum {
    MONEYTOOL_TEXT_BUDGET = 24000,
    MONEYTOOL_NOT_SHOWN_RESERVE = 128,
    MONEYTOOL_ARG_NAME_SHOWN = 64,
    MONEYTOOL_UUID_TEXT_CAP = 37,
    MONEYTOOL_EVENT_CANCELLED = 3
};

typedef enum {
    MONEYTOOL_STATE_IMPORTED,
    MONEYTOOL_STATE_FINAL,
    MONEYTOOL_STATE_FINAL_EMPTY,
    MONEYTOOL_STATE_NOT_STARTED,
    MONEYTOOL_STATE_NOTHING_TAKEN,
    MONEYTOOL_STATE_RUNNING
} moneytool_state_t;

typedef struct {
    int32_t night;
    moneytool_state_t state;
    bool final;
    bool started;
    int64_t start_utc;
    int64_t end_utc;
    const sales_night_t *stored;
    const sales_night_t *record;
    const forecast_t *forecast;
    const cal_entry_t *events[MONEYTOOL_EVENTS_PER_NIGHT];
    size_t n_events;
} moneytool_night_t;

typedef enum { MONEYTOOL_ARG_ABSENT, MONEYTOOL_ARG_GIVEN, MONEYTOOL_ARG_BAD } moneytool_arg_t;

void moneytool_put(core_buf_t *text, const char *literal);
void moneytool_put_u64(core_buf_t *text, uint64_t value);
void moneytool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many);
void moneytool_put_cents(core_buf_t *text, int64_t cents);
void moneytool_put_signed_cents(core_buf_t *text, int64_t cents);
void moneytool_put_percent(core_buf_t *text, int64_t difference, int64_t expected);
void moneytool_put_date(core_buf_t *text, int32_t night);
void moneytool_put_weekday(core_buf_t *text, int32_t night, bool full_name);
void moneytool_put_local_time(core_buf_t *text, int64_t utc);
void moneytool_put_uuid(core_buf_t *text, const uint8_t id[16]);
void moneytool_put_event_name(core_buf_t *text, const cal_entry_t *event);
void moneytool_put_arg_name(core_buf_t *text, core_str_t name);

const moneytool_ctx_t *moneytool_bound(const void *ctx);
bool moneytool_night_valid(int32_t night);
int64_t moneytool_now(const moneytool_ctx_t *ctx);

bool moneytool_args_object(const json_value_t *args, core_buf_t *text);
bool moneytool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text);
const json_value_t *moneytool_arg(const json_value_t *args, const char *name);
moneytool_arg_t moneytool_arg_night(const json_value_t *args, const char *name, int32_t *night, core_buf_t *text);
moneytool_arg_t moneytool_arg_cents(const json_value_t *args, const char *name, int64_t *cents, core_buf_t *text);
bool moneytool_required(moneytool_arg_t got, const char *name, core_buf_t *text);
void moneytool_put_line(core_buf_t *text, const char *line);
bool moneytool_fail(core_buf_t *text, const char *message);

void moneytool_night_view(const moneytool_ctx_t *ctx, int32_t night, moneytool_night_t *view);
bool moneytool_night_listed(const moneytool_night_t *view);
int64_t moneytool_income(const sales_night_t *record);
void moneytool_put_forecast(core_buf_t *text, const forecast_t *forecast);
void moneytool_put_versus(core_buf_t *text, int64_t actual, int64_t expected);
void moneytool_put_difference(core_buf_t *text, const moneytool_night_t *view);
void moneytool_put_table_full(core_buf_t *text);
void moneytool_put_income_sum(core_buf_t *text, int64_t bar, int64_t door, const int64_t *other);
void moneytool_put_payments_segments(core_buf_t *text, int64_t cash, int64_t card, int64_t other, int64_t tips);
void moneytool_put_night_line(core_buf_t *text, const moneytool_night_t *view);

bool moneytool_get_night_income(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool moneytool_list_income(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool moneytool_set_night_forecast(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

void moneytool_write_night(const moneytool_ctx_t *ctx, int32_t night, core_buf_t *text);
void moneytool_write_range(const moneytool_ctx_t *ctx, int32_t from_night, int32_t to_night, uint32_t offset,
                           core_buf_t *text);
#endif
