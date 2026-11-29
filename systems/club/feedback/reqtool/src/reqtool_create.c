#include <string.h>

#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static const char *const create_names[] = {"title", "body"};
static const reqtool_keys_t create_keys = {create_names, sizeof create_names / sizeof create_names[0],
                                           "title and body"};

typedef struct {
    reqtool_text_t title;
    reqtool_text_t body;
} create_args_t;

static bool read_create(const reqtool_run_t *run, const json_value_t *args, create_args_t *got) {
    return reqtool_args_object(run, args, true) && reqtool_args_known(run, args, &create_keys) &&
           reqtool_arg_text(run, args, &reqtool_title_rule, true, &got->title) &&
           reqtool_arg_text(run, args, &reqtool_body_rule, false, &got->body) && reqtool_signed_in(run);
}

static requests_open_t make_open(const reqtool_run_t *run, uint8_t kind, const create_args_t *got) {
    requests_open_t open;
    memset(&open, 0, sizeof open);
    open.at = reqtool_now(run);
    open.author = reqtool_caller(run);
    open.title_len = (uint16_t)got->title.len;
    open.body_len = (uint16_t)got->body.len;
    open.kind = kind;
    return open;
}

static void answer_added(const reqtool_run_t *run, uint32_t id, bool complete) {
    reqtool_put(run->text, "Added ");
    reqtool_put_id(run->text, id);
    if (complete) {
        reqtool_put(run->text, ".\n");
    } else {
        reqtool_put(run->text, ", but its text was not fully stored; call edit_request with id ");
        reqtool_put_id(run->text, id);
        reqtool_put(run->text, " and the same title and body to send it again.\n");
        *run->is_error = true;
    }
    reqtool_put_line(run, id);
}

static bool create(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error, uint8_t kind) {
    reqtool_run_t run = reqtool_start(ctx, text, is_error);
    create_args_t got;
    core_str_t title, body;
    requests_open_t open;
    reqtool_result_t result;
    bool complete = false;
    if (!read_create(&run, args, &got)) return reqtool_finish(&run);
    if (!reqtool_stage(&run, &got.title, &title) || !reqtool_stage(&run, &got.body, &body)) return false;
    open = make_open(&run, kind, &got);
    result = reqtool_submit(run.ctx, REQUESTS_OPEN, &open, sizeof open, REQUESTS_OPENED);
    if (result.outcome == REQTOOL_STORED) {
        complete = reqtool_send_text(run.ctx, result.id, REQUESTS_FIELD_TITLE, title) &&
                   reqtool_send_text(run.ctx, result.id, REQUESTS_FIELD_BODY, body);
    }
    core_buf_truncate(text, 0);
    if (result.outcome == REQTOOL_STORED) answer_added(&run, result.id, complete);
    else reqtool_put_failure(&run, &result, 0);
    return reqtool_finish(&run);
}

bool reqtool_request_feature(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return create(ctx, args, text, is_error, REQUESTS_FEATURE);
}

bool reqtool_report_bug(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return create(ctx, args, text, is_error, REQUESTS_BUG);
}
