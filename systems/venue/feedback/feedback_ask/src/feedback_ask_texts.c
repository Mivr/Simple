#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argtext/argtext.h"
#include "systems/venue/feedback/feedback_ask/src/feedback_ask_glue.h"

static const char *const feedback_ask_create_names[] = {"title", "body"};
static const char *const feedback_ask_comment_names[] = {"id", "text"};
static const char *const feedback_ask_edit_names[] = {"id", "title", "body"};

static const args_keys feedback_ask_create_keys = {.names = feedback_ask_create_names, .count = 2,
                                                   .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument ",
                                                   .after = "; the arguments are title and body"};

static const args_keys feedback_ask_comment_keys = {.names = feedback_ask_comment_names, .count = 2,
                                                    .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument ",
                                                    .after = "; the arguments are id and text"};

static const args_keys feedback_ask_edit_keys = {.names = feedback_ask_edit_names, .count = 3,
                                                 .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument ",
                                                 .after = "; the arguments are id, title and body"};

static const args_field feedback_ask_title_required = {
    .name = "title", .missing = "title is required", .wrong = "title must be a string",
    .bad = "title must be one line without control characters", .low = 1, .high = FEEDBACK_TITLE_MAX};

static const args_field feedback_ask_title_optional = {
    .name = "title", .missing = NULL, .wrong = "title must be a string",
    .bad = "title must be one line without control characters", .low = 1, .high = FEEDBACK_TITLE_MAX};

static const args_field feedback_ask_body_field = {
    .name = "body", .missing = NULL, .wrong = "body must be a string",
    .bad = "body may contain line breaks and tabs but no other control characters", .low = 0,
    .high = FEEDBACK_BODY_MAX};

static const args_field feedback_ask_text_field = {
    .name = "text", .missing = "text is required", .wrong = "text must be a string",
    .bad = "text may contain line breaks and tabs but no other control characters", .low = 1,
    .high = FEEDBACK_COMMENT_MAX};

static void feedback_ask_send_open(const feedback_ask_run *run, uint8_t kind, const feedback_ask_texts *texts) {
    feedback_open request = {.call = *run->call, .kind = kind};
    unsigned char *tail = NULL;
    request.title_bytes = (uint16_t)texts->first.len;
    request.body_bytes = (uint16_t)texts->second.len;
    tail = feedback_ask_emit_feedback_open(run->out, &request, feedback_ask_texts_bytes(texts));
    if (tail == NULL) return;
    feedback_ask_put_texts(tail, texts);
    ev_commit(run->out);
}

static void feedback_ask_create(const feedback_ask_run *run, uint8_t kind) {
    feedback_ask_texts texts = {.first = {NULL, 0}, .second = {NULL, 0}};
    (void)args_known(run->reader, &feedback_ask_create_keys);
    (void)argtext_feedback_line(run->reader, &feedback_ask_title_required, &texts.first);
    (void)argtext_feedback_lines(run->reader, &feedback_ask_body_field, &texts.second);
    feedback_ask_signed_in(run);
    if (args_failing(run->reader)) {
        feedback_ask_refuse(run);
        return;
    }
    feedback_ask_send_open(run, kind, &texts);
}

void feedback_ask_feature(const feedback_ask_run *run) {
    feedback_ask_create(run, FEEDBACK_KIND_FEATURE);
}

void feedback_ask_bug(const feedback_ask_run *run) {
    feedback_ask_create(run, FEEDBACK_KIND_BUG);
}

void feedback_ask_comment(const feedback_ask_run *run) {
    feedback_comment request = {.call = *run->call};
    core_str_t said = {NULL, 0};
    unsigned char *tail = NULL;
    (void)args_known(run->reader, &feedback_ask_comment_keys);
    (void)feedback_ask_request(run, &feedback_ask_id_field, &request.request);
    (void)argtext_feedback_lines(run->reader, &feedback_ask_text_field, &said);
    feedback_ask_signed_in(run);
    if (args_failing(run->reader)) {
        feedback_ask_refuse(run);
        return;
    }
    request.text_bytes = (uint16_t)said.len;
    tail = feedback_ask_emit_feedback_comment(run->out, &request, (uint32_t)said.len);
    if (tail == NULL) return;
    feedback_ask_put_texts(tail, &(feedback_ask_texts){.first = said, .second = {NULL, 0}});
    ev_commit(run->out);
}

static void feedback_ask_send_edit(const feedback_ask_run *run, feedback_edit *request,
                                   const feedback_ask_texts *texts) {
    unsigned char *tail = NULL;
    request->title_bytes = (uint16_t)texts->first.len;
    request->body_bytes = (uint16_t)texts->second.len;
    tail = feedback_ask_emit_feedback_edit(run->out, request, feedback_ask_texts_bytes(texts));
    if (tail == NULL) return;
    feedback_ask_put_texts(tail, texts);
    ev_commit(run->out);
}

void feedback_ask_edit(const feedback_ask_run *run) {
    feedback_edit request = {.call = *run->call};
    feedback_ask_texts texts = {.first = {NULL, 0}, .second = {NULL, 0}};
    args_rc titled = ARGS_FAILED;
    args_rc bodied = ARGS_FAILED;
    (void)args_known(run->reader, &feedback_ask_edit_keys);
    (void)feedback_ask_request(run, &feedback_ask_id_field, &request.request);
    titled = argtext_feedback_line(run->reader, &feedback_ask_title_optional, &texts.first);
    bodied = argtext_feedback_lines(run->reader, &feedback_ask_body_field, &texts.second);
    if (titled == ARGS_ABSENT && bodied == ARGS_ABSENT) args_fail(run->reader, "give title, body or both");
    feedback_ask_signed_in(run);
    if (args_failing(run->reader)) {
        feedback_ask_refuse(run);
        return;
    }
    request.edits = (uint8_t)((titled == ARGS_GIVEN ? FEEDBACK_EDITS_TITLE : 0) |
                              (bodied == ARGS_GIVEN ? FEEDBACK_EDITS_BODY : 0));
    feedback_ask_send_edit(run, &request, &texts);
}
