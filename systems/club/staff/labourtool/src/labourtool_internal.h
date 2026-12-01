#ifndef LABOURTOOL_SRC_INTERNAL_H
#define LABOURTOOL_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/staff/labourtool/labourtool.h"

enum {
    LABOURTOOL_OFFSET_MAX = 8192,
    LABOURTOOL_ARG_NAME_SHOWN = 64,
    LABOURTOOL_MINUTE_S = 60,
    LABOURTOOL_HOUR_S = 3600,
    LABOURTOOL_DAY_S = 86400,
    LABOURTOOL_WEEK_DAYS = 7,
    LABOURTOOL_CENTS_PER_EURO = 100,
    LABOURTOOL_DEFAULT_NIGHTS = 7,
    LABOURTOOL_CONTRACT_MAX = 64,
    LABOURTOOL_FIRST_HOUR = 12,
    LABOURTOOL_RULES = 16
};

typedef enum { LABOURTOOL_ARG_ABSENT, LABOURTOOL_ARG_GIVEN, LABOURTOOL_ARG_BAD } labourtool_arg_t;

typedef enum {
    LABOURTOOL_ANSWERED,
    LABOURTOOL_REFUSED,
    LABOURTOOL_NO_FACT,
    LABOURTOOL_NOT_RECORDED
} labourtool_outcome_t;

typedef enum { LABOURTOOL_OBJECT_CONTRACT, LABOURTOOL_OBJECT_ROLE, LABOURTOOL_OBJECT_SCHEDULE } labourtool_object_t;

typedef struct {
    labourtool_outcome_t outcome;
    uint8_t reason;
    size_t fact;
} labourtool_result_t;

typedef struct {
    labourtool_ctx_t *ctx;
    const contracts_slice_t *contracts;
    const shifts_slice_t *shifts;
    const cal_slice_t *cal;
    const sales_slice_t *sales;
    const people_slice_t *people;
    const fiscal_slice_t *fiscal;
    uint32_t caller;
    int64_t now_utc;
    int32_t today;
    int32_t tonight;
} labourtool_run_t;

typedef struct {
    int64_t start_utc;
    int64_t end_utc;
    uint32_t person;
    int32_t night;
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint32_t event_first;
    uint8_t event[CLUB_ID_BYTES];
} labourtool_shift_t;

typedef struct {
    int32_t from_day;
    int32_t to_day;
    int32_t first_month;
    int32_t last_month;
} labourtool_range_t;

typedef struct {
    core_buf_t *text;
    size_t offset;
    size_t index;
    size_t shown;
    size_t not_shown;
    size_t limit;
    size_t mark;
} labourtool_page_t;

typedef bool (*labourtool_body_t)(labourtool_run_t *run, const json_value_t *args, core_buf_t *text);

void labourtool_put(core_buf_t *text, const char *literal);
void labourtool_put_line(core_buf_t *text, const char *line);
bool labourtool_fail(core_buf_t *text, const char *message);
void labourtool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many);
void labourtool_put_hm(core_buf_t *text, int64_t minutes);
void labourtool_put_cents(core_buf_t *text, int64_t cents);
void labourtool_put_date(core_buf_t *text, int32_t day);
void labourtool_put_month(core_buf_t *text, int32_t day);
void labourtool_put_wkd(core_buf_t *text, int32_t day);
void labourtool_put_weekday(core_buf_t *text, int32_t day);
void labourtool_put_clock(core_buf_t *text, int64_t utc);
void labourtool_put_hour_label(core_buf_t *text, uint32_t hour);
void labourtool_put_name(core_buf_t *text, const labourtool_run_t *run, uint32_t person);
void labourtool_put_person(core_buf_t *text, const labourtool_run_t *run, uint32_t person);
void labourtool_put_position(core_buf_t *text, const labourtool_run_t *run, uint8_t position);
void labourtool_put_arg_name(core_buf_t *text, core_str_t name);
void labourtool_put_range(core_buf_t *text, const labourtool_range_t *range);

void labourtool_page_start(labourtool_page_t *page, core_buf_t *text, size_t offset);
void labourtool_page_begin(labourtool_page_t *page);
void labourtool_page_end(labourtool_page_t *page);
void labourtool_page_finish(const labourtool_page_t *page, const char *what);

bool labourtool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text);
const json_value_t *labourtool_arg(const json_value_t *args, const char *name);
bool labourtool_required(const char *name, core_buf_t *text);
bool labourtool_whole_number(const json_value_t *value, uint32_t min, uint32_t max, uint32_t *out);
void labourtool_put_bad_whole(core_buf_t *text, const char *name, uint32_t min, uint32_t max);
bool labourtool_day_of(const json_value_t *value, int32_t *day);
labourtool_arg_t labourtool_arg_day(const json_value_t *args, const char *name, int32_t *day, core_buf_t *text);
labourtool_arg_t labourtool_arg_month(const json_value_t *args, const char *name, int32_t *month_first,
                                      core_buf_t *text);
labourtool_arg_t labourtool_arg_person(const labourtool_run_t *run, const json_value_t *args, uint32_t *person,
                                       core_buf_t *text);
labourtool_arg_t labourtool_arg_position(const labourtool_run_t *run, const json_value_t *args, uint8_t *position,
                                         core_buf_t *text);
labourtool_arg_t labourtool_arg_bool(const json_value_t *args, const char *name, bool *value, core_buf_t *text);
bool labourtool_arg_offset(const json_value_t *args, size_t *offset, core_buf_t *text);
labourtool_arg_t labourtool_arg_choice(const json_value_t *args, const char *name, const char *const *words,
                                       size_t n_words, uint8_t *choice);

const ev_type_t *labourtool_row(uint16_t type);
labourtool_result_t labourtool_submit(labourtool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                      uint16_t expected);
bool labourtool_fact(const labourtool_ctx_t *ctx, const labourtool_result_t *result, uint16_t type, void *payload,
                     size_t bytes);

void labourtool_put_words(core_buf_t *text, labourtool_object_t object, uint8_t reason);
bool labourtool_refuse(core_buf_t *text, labourtool_object_t object, uint8_t reason, const char *done);
bool labourtool_not_recorded(core_buf_t *text, const char *done);

const char *labourtool_kind_word(uint8_t kind);
const char *labourtool_rule_word(uint8_t rule);
void labourtool_put_contract_line(core_buf_t *text, const labourtool_run_t *run, const contracts_contract_t *contract);
void labourtool_put_terms(core_buf_t *text, const contracts_contract_t *contract);
void labourtool_put_positions_line(core_buf_t *text, const labourtool_run_t *run);

uint32_t labourtool_next_person(const shifts_slice_t *shifts, uint32_t after);
uint32_t labourtool_next_declared(const labourtool_run_t *run, uint32_t after, const labourtool_range_t *range);
bool labourtool_next_shift(const labourtool_run_t *run, uint32_t person, const labourtool_shift_t *after,
                           int64_t from_utc, int64_t to_utc, labourtool_shift_t *out);
bool labourtool_shift_minutes(const labourtool_run_t *run, const labourtool_shift_t *shift,
                              contracts_minutes_t *out);
const contracts_contract_t *labourtool_contract_in(const labourtool_run_t *run, uint32_t person,
                                                   const labourtool_range_t *range);
int64_t labourtool_night_start(int32_t night);

bool labourtool_list_contracts(labourtool_run_t *run, const json_value_t *args, core_buf_t *text);
bool labourtool_set_contract(labourtool_run_t *run, const json_value_t *args, core_buf_t *text);
bool labourtool_set_role(labourtool_run_t *run, const json_value_t *args, core_buf_t *text);
bool labourtool_report(labourtool_run_t *run, const json_value_t *args, core_buf_t *text);
bool labourtool_coverage(labourtool_run_t *run, const json_value_t *args, core_buf_t *text);
bool labourtool_approve(labourtool_run_t *run, const json_value_t *args, core_buf_t *text);
bool labourtool_export(labourtool_run_t *run, const json_value_t *args, core_buf_t *text);

bool labourtool_serve(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error, labourtool_body_t body);
bool labourtool_contracts_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool labourtool_set_contract_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool labourtool_set_role_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool labourtool_report_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool labourtool_coverage_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool labourtool_approve_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool labourtool_export_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
#endif
