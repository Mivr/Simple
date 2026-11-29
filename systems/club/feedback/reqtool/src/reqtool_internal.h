#ifndef REQTOOL_SRC_INTERNAL_H
#define REQTOOL_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/feedback/reqtool/reqtool.h"

enum {
    REQTOOL_TEXT_BUDGET = 24000,
    REQTOOL_LAST_LINE_RESERVE = 200,
    REQTOOL_FACTS_CAP = 2,
    REQTOOL_KEY_SHOWN = 64,
    REQTOOL_DAY_S = 86400,
    REQTOOL_RECENT_DAYS = REQTOOL_RECENT_S / REQTOOL_DAY_S,
    REQTOOL_TIME_BYTES = 16
};

_Static_assert(REQTOOL_RECENT_S % REQTOOL_DAY_S == 0, "the recent window is a whole number of days");

typedef struct {
    const reqtool_ctx_t *ctx;
    core_buf_t *text;
    bool *is_error;
} reqtool_run_t;

typedef struct {
    const char *const *names;
    size_t n_names;
    const char *list;
} reqtool_keys_t;

typedef struct {
    const char *name;
    size_t max;
    bool multiline;
    bool needs_text;
} reqtool_text_rule_t;

typedef struct {
    core_str_t trimmed;
    size_t len;
    bool given;
} reqtool_text_t;

typedef enum { REQTOOL_STORED, REQTOOL_REFUSED, REQTOOL_NOT_STORED } reqtool_outcome_t;

typedef struct {
    reqtool_outcome_t outcome;
    uint32_t id;
    requests_rejected_t rejected;
} reqtool_result_t;

enum { REQTOOL_OPEN_WORD = 0xFF };

typedef struct {
    const char *word;
    uint8_t status;
} reqtool_status_word_t;

extern const reqtool_text_rule_t reqtool_title_rule;
extern const reqtool_text_rule_t reqtool_body_rule;
extern const reqtool_text_rule_t reqtool_comment_rule;
extern const reqtool_text_rule_t reqtool_note_rule;

bool reqtool_request_feature(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool reqtool_report_bug(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool reqtool_list_requests(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool reqtool_get_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool reqtool_comment_on_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool reqtool_edit_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool reqtool_withdraw_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool reqtool_set_request_status(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

reqtool_run_t reqtool_start(const void *ctx, core_buf_t *text, bool *is_error);
bool reqtool_finish(const reqtool_run_t *run);
bool reqtool_fail(const reqtool_run_t *run, const char *message);
bool reqtool_fail_arg(const reqtool_run_t *run, const char *name, const char *rest);
uint32_t reqtool_caller(const reqtool_run_t *run);
int64_t reqtool_now(const reqtool_run_t *run);

void reqtool_put(core_buf_t *text, const char *literal);
void reqtool_put_number(core_buf_t *text, uint64_t number);
void reqtool_put_id(core_buf_t *text, uint32_t id);
void reqtool_put_date(core_buf_t *text, int64_t utc);
void reqtool_put_time(core_buf_t *text, int64_t utc);
void reqtool_put_name(const reqtool_run_t *run, uint32_t person);
size_t reqtool_name_bytes(const reqtool_run_t *run, uint32_t person);
void reqtool_put_indented(core_buf_t *text, core_str_t lines);
size_t reqtool_indented_bytes(core_str_t lines);
void reqtool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many);
core_str_t reqtool_utf8_cut(core_str_t text, size_t max);

const char *reqtool_kind_word(uint8_t kind);
const char *reqtool_status_word(uint8_t kind, uint8_t status);
bool reqtool_find_status(core_str_t word, bool open_allowed, reqtool_status_word_t *found);
bool reqtool_find_kind(core_str_t word, uint8_t *kind);

void reqtool_put_line(const reqtool_run_t *run, uint32_t id);
void reqtool_put_status_of(const reqtool_run_t *run, const requests_entry_t *entry);

bool reqtool_args_object(const reqtool_run_t *run, const json_value_t *args, bool has_required);
bool reqtool_args_known(const reqtool_run_t *run, const json_value_t *args, const reqtool_keys_t *keys);
bool reqtool_arg_text(const reqtool_run_t *run, const json_value_t *args, const reqtool_text_rule_t *rule,
                      bool required, reqtool_text_t *out);
bool reqtool_arg_request(const reqtool_run_t *run, const json_value_t *args, const char *name, bool required,
                         uint32_t *id);
bool reqtool_arg_range(const reqtool_run_t *run, const json_value_t *args, const char *name, int64_t lowest,
                       int64_t highest, int64_t *value);
bool reqtool_arg_bool(const reqtool_run_t *run, const json_value_t *args, const char *name, bool *value);
bool reqtool_signed_in(const reqtool_run_t *run);
bool reqtool_given(const json_value_t *args, const char *name);
size_t reqtool_copy_text(const reqtool_text_t *source, char *out, size_t cap);
bool reqtool_stage(const reqtool_run_t *run, const reqtool_text_t *source, core_str_t *staged);

reqtool_result_t reqtool_submit(const reqtool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                uint16_t expected);
bool reqtool_send_text(const reqtool_ctx_t *ctx, uint32_t owner, uint8_t field, core_str_t text);
void reqtool_put_refusal(const reqtool_run_t *run, const requests_rejected_t *rejected, uint32_t duplicate_of);
void reqtool_put_not_stored(const reqtool_run_t *run);
void reqtool_put_failure(const reqtool_run_t *run, const reqtool_result_t *result, uint32_t duplicate_of);

void reqtool_put_history(const reqtool_run_t *run, uint32_t id);
void reqtool_put_comments(const reqtool_run_t *run, uint32_t id, size_t newest);
size_t reqtool_comment_total(const reqtool_ctx_t *ctx, uint32_t id);
#endif
