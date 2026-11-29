#include <string.h>

#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static const char *const comment_names[] = {"id", "text"};
static const reqtool_keys_t comment_keys = {comment_names, sizeof comment_names / sizeof comment_names[0],
                                            "id and text"};
static const char *const edit_names[] = {"id", "title", "body"};
static const reqtool_keys_t edit_keys = {edit_names, sizeof edit_names / sizeof edit_names[0], "id, title and body"};

typedef struct {
    uint32_t id;
    reqtool_text_t title;
    reqtool_text_t body;
} edit_args_t;

static bool read_comment(const reqtool_run_t *run, const json_value_t *args, uint32_t *id, reqtool_text_t *said) {
    return reqtool_args_object(run, args, true) && reqtool_args_known(run, args, &comment_keys) &&
           reqtool_arg_request(run, args, "id", true, id) &&
           reqtool_arg_text(run, args, &reqtool_comment_rule, true, said) && reqtool_signed_in(run);
}

static reqtool_result_t submit_comment(const reqtool_run_t *run, uint32_t id, size_t len) {
    requests_comment_t comment;
    memset(&comment, 0, sizeof comment);
    comment.at = reqtool_now(run);
    comment.request = id;
    comment.author = reqtool_caller(run);
    comment.len = (uint16_t)len;
    return reqtool_submit(run->ctx, REQUESTS_COMMENT, &comment, sizeof comment, REQUESTS_COMMENTED);
}

static void answer_commented(const reqtool_run_t *run, uint32_t id, bool complete) {
    reqtool_put(run->text, "Comment added to ");
    reqtool_put_id(run->text, id);
    if (complete) {
        reqtool_put(run->text, ".\n");
    } else {
        reqtool_put(run->text, ", but its text was not fully stored; add it again with comment_on_request.\n");
        *run->is_error = true;
    }
    reqtool_put_line(run, id);
}

bool reqtool_comment_on_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    reqtool_run_t run = reqtool_start(ctx, text, is_error);
    reqtool_text_t said;
    reqtool_result_t result;
    core_str_t staged;
    uint32_t id;
    bool complete = false;
    if (!read_comment(&run, args, &id, &said)) return reqtool_finish(&run);
    if (!reqtool_stage(&run, &said, &staged)) return false;
    result = submit_comment(&run, id, said.len);
    if (result.outcome == REQTOOL_STORED) {
        complete = reqtool_send_text(run.ctx, result.id, REQUESTS_FIELD_COMMENT, staged);
    }
    core_buf_truncate(text, 0);
    if (result.outcome == REQTOOL_STORED) answer_commented(&run, id, complete);
    else reqtool_put_failure(&run, &result, 0);
    return reqtool_finish(&run);
}

static bool read_edit(const reqtool_run_t *run, const json_value_t *args, edit_args_t *got) {
    if (!reqtool_args_object(run, args, true) || !reqtool_args_known(run, args, &edit_keys) ||
        !reqtool_arg_request(run, args, "id", true, &got->id) ||
        !reqtool_arg_text(run, args, &reqtool_title_rule, false, &got->title) ||
        !reqtool_arg_text(run, args, &reqtool_body_rule, false, &got->body)) {
        return false;
    }
    if (!got->title.given && !got->body.given) return reqtool_fail(run, "give title, body or both");
    return reqtool_signed_in(run);
}

static reqtool_result_t submit_edit(const reqtool_run_t *run, const edit_args_t *got) {
    requests_edit_t edit;
    memset(&edit, 0, sizeof edit);
    edit.at = reqtool_now(run);
    edit.request = got->id;
    edit.by = reqtool_caller(run);
    edit.title_len = (uint16_t)got->title.len;
    edit.body_len = (uint16_t)got->body.len;
    edit.edits = (uint8_t)((got->title.given ? REQUESTS_EDITS_TITLE : 0) | (got->body.given ? REQUESTS_EDITS_BODY : 0));
    return reqtool_submit(run->ctx, REQUESTS_EDIT, &edit, sizeof edit, REQUESTS_EDITED);
}

static const char *edited_fields(const edit_args_t *got) {
    if (got->title.given && got->body.given) return "the title and the body";
    return got->title.given ? "the title" : "the body";
}

static void answer_edited(const reqtool_run_t *run, const edit_args_t *got, bool complete) {
    reqtool_put(run->text, "Edited ");
    reqtool_put_id(run->text, got->id);
    if (complete) {
        reqtool_put(run->text, " (");
        reqtool_put(run->text, edited_fields(got));
        reqtool_put(run->text, ").\n");
    } else {
        reqtool_put(run->text, ", but the new text was not fully stored; call edit_request again with the same "
                               "text.\n");
        *run->is_error = true;
    }
    reqtool_put_line(run, got->id);
}

static bool send_edit(const reqtool_ctx_t *ctx, uint32_t id, core_str_t title, core_str_t body) {
    return reqtool_send_text(ctx, id, REQUESTS_FIELD_TITLE, title) &&
           reqtool_send_text(ctx, id, REQUESTS_FIELD_BODY, body);
}

bool reqtool_edit_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    reqtool_run_t run = reqtool_start(ctx, text, is_error);
    edit_args_t got;
    reqtool_result_t result;
    core_str_t title, body;
    bool complete = false;
    if (!read_edit(&run, args, &got)) return reqtool_finish(&run);
    if (!reqtool_stage(&run, &got.title, &title) || !reqtool_stage(&run, &got.body, &body)) return false;
    result = submit_edit(&run, &got);
    if (result.outcome == REQTOOL_STORED) complete = send_edit(run.ctx, got.id, title, body);
    core_buf_truncate(text, 0);
    if (result.outcome == REQTOOL_STORED) answer_edited(&run, &got, complete);
    else reqtool_put_failure(&run, &result, 0);
    return reqtool_finish(&run);
}
