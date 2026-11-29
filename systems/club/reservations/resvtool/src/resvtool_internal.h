#ifndef RESVTOOL_INTERNAL_H
#define RESVTOOL_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "systems/club/people/people/people.h"
#include "systems/club/reservations/resvtool/resvtool.h"

enum {
    RESVTOOL_LIST = 0,
    RESVTOOL_GET,
    RESVTOOL_UPDATE,
    RESVTOOL_CANCEL,
    RESVTOOL_REINSTATE,
    RESVTOOL_BOOK,
    RESVTOOL_N_TOOLS
};

enum {
    RESVTOOL_TEXT_BUDGET = 24000,
    RESVTOOL_CLOSING_RESERVE = 200,
    RESVTOOL_KEY_SHOWN = 64,
    RESVTOOL_VIEWS_CAP = RESV_CAP + RESV_CHANGES_CAP,
    RESVTOOL_UUID_TEXT_BYTES = 37,
    RESVTOOL_ARRIVAL_TEXT_BYTES = 5
};

typedef struct {
    resvtool_ctx_t *ctx;
    const resv_slice_t *core;
    const resv_texts_t *texts;
    const cal_slice_t *calendar;
    const people_slice_t *people;
    core_buf_t *text;
    bool *is_error;
} resvtool_run_t;

typedef struct {
    bool given;
    core_str_t value;
} resvtool_text_arg_t;

typedef struct {
    bool given;
    int64_t value;
} resvtool_number_arg_t;

typedef struct {
    const char *name;
    size_t min;
    size_t max;
} resvtool_text_rule_t;

typedef enum { RESVTOOL_ACCEPTED = 0, RESVTOOL_REFUSED, RESVTOOL_NOT_RECORDED } resvtool_outcome_t;

typedef enum { RESVTOOL_TEXTS_SENT = 0, RESVTOOL_TEXT_REFUSED, RESVTOOL_TEXT_LOST } resvtool_texts_outcome_t;

typedef struct {
    resvtool_outcome_t outcome;
    resvtool_texts_outcome_t texts;
    uint8_t text_field;
    resv_request_t requested;
    resv_rejected_t rejected;
} resvtool_result_t;

typedef struct {
    resv_request_t request;
    core_str_t text[RESV_TEXT_FIELDS];
} resvtool_ask_t;

extern const resvtool_text_rule_t resvtool_table_rule;
extern const resvtool_text_rule_t resvtool_notes_rule;
extern const resvtool_text_rule_t resvtool_reason_rule;
extern const resvtool_text_rule_t resvtool_name_rule;
extern const resvtool_text_rule_t resvtool_phone_rule;
extern const resvtool_text_rule_t resvtool_email_rule;

bool resvtool_list_reservations(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool resvtool_get_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool resvtool_update_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool resvtool_cancel_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool resvtool_reinstate_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool resvtool_book_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

bool resvtool_start(void *ctx, core_buf_t *text, bool *is_error, resvtool_run_t *run);
bool resvtool_finish(const resvtool_run_t *run);
void resvtool_fail(const resvtool_run_t *run, const char *line);
void resvtool_fail_arg(const resvtool_run_t *run, const char *name, const char *rest);
void resvtool_refusal(const resvtool_run_t *run, const char *line);

void resvtool_put(core_buf_t *text, const char *literal);
void resvtool_put_number(core_buf_t *text, uint64_t number);
void resvtool_put_value(core_buf_t *text, core_str_t value);
void resvtool_put_padded(core_buf_t *text, const char *bytes, size_t cap);
void resvtool_put_uuid(core_buf_t *text, const uint8_t id[CLUB_ID_BYTES]);
void resvtool_put_day(core_buf_t *text, int32_t day);
void resvtool_put_time(core_buf_t *text, int64_t utc);
void resvtool_put_arrival(core_buf_t *text, uint16_t minutes);
void resvtool_put_fields(core_buf_t *text, uint8_t fields);
void resvtool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many);
void resvtool_put_person(const resvtool_run_t *run, uint32_t person);
const char *resvtool_status_word(uint8_t status);
const char *resvtool_mark_word(uint8_t mark);
core_str_t resvtool_padded_str(const char *bytes, size_t cap);

bool resvtool_args_known(const resvtool_run_t *run, const json_value_t *args, const char *const *names, size_t n);
bool resvtool_arg_uuid(const resvtool_run_t *run, const json_value_t *args, const char *name, const char *example,
                       uint8_t id[CLUB_ID_BYTES]);
bool resvtool_arg_reservation(const resvtool_run_t *run, const json_value_t *args, uint8_t id[CLUB_ID_BYTES]);
bool resvtool_arg_date(const resvtool_run_t *run, const json_value_t *args, int32_t *day);
bool resvtool_arg_bool(const resvtool_run_t *run, const json_value_t *args, const char *name, bool *value);
bool resvtool_arg_offset(const resvtool_run_t *run, const json_value_t *args, resvtool_number_arg_t *offset);
bool resvtool_arg_text(const resvtool_run_t *run, const json_value_t *args, const resvtool_text_rule_t *rule,
                       bool required, resvtool_text_arg_t *out);
bool resvtool_arg_party(const resvtool_run_t *run, const json_value_t *args, bool required,
                        resvtool_number_arg_t *party);
bool resvtool_arg_arrival(const resvtool_run_t *run, const json_value_t *args, bool required,
                          resvtool_number_arg_t *arrival);
bool resvtool_arg_language(const resvtool_run_t *run, const json_value_t *args, char lang[2]);
bool resvtool_given(const json_value_t *args, const char *name);
bool resvtool_values_allowed(const resvtool_run_t *run, const resvtool_number_arg_t *party,
                             const resvtool_number_arg_t *arrival);
bool resvtool_known_event(const cal_entry_t *entry);

resvtool_result_t resvtool_ask(const resvtool_run_t *run, resvtool_ask_t *ask);
void resvtool_ask_and_answer(const resvtool_run_t *run, resvtool_ask_t *ask);
void resvtool_refuse_party(const resvtool_run_t *run);
void resvtool_answer(const resvtool_run_t *run, const resvtool_ask_t *ask, const resvtool_result_t *result);
void resvtool_put_refusal_line(const resvtool_run_t *run, const resvtool_ask_t *ask, const resv_rejected_t *rejected);

void resvtool_put_event(const resvtool_run_t *run, const uint8_t event[CLUB_ID_BYTES]);
bool resvtool_put_block(const resvtool_run_t *run, const uint8_t id[CLUB_ID_BYTES]);
void resvtool_put_history(const resvtool_run_t *run, const uint8_t id[CLUB_ID_BYTES]);

#endif
