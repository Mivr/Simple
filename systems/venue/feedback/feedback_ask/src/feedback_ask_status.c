#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/view/argtext/argtext.h"
#include "systems/venue/feedback/feedback_ask/src/feedback_ask_glue.h"

static const char *const feedback_ask_withdraw_names[] = {"id", "note"};
static const char *const feedback_ask_status_names[] = {"id", "status", "duplicate_of", "note"};

static const char feedback_ask_status_text[] = "status must be one of idea, reported, accepted, confirmed, planned, "
                                               "in_progress, implemented, fixed, declined, duplicate";

static const args_keys feedback_ask_withdraw_keys = {.names = feedback_ask_withdraw_names, .count = 2,
                                                     .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument ",
                                                     .after = "; the arguments are id and note"};

static const args_keys feedback_ask_status_keys = {.names = feedback_ask_status_names, .count = 4,
                                                   .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument ",
                                                   .after = "; the arguments are id, status, duplicate_of and note"};

static const args_field feedback_ask_note_field = {.name = "note", .missing = NULL, .wrong = "note must be a string",
                                                   .bad = "note must be one line without control characters",
                                                   .low = 0, .high = FEEDBACK_NOTE_MAX};

static const args_field feedback_ask_word_field = {.name = "status", .missing = "status is required",
                                                   .wrong = feedback_ask_status_text, .bad = NULL, .low = 0,
                                                   .high = 0};

static const args_field feedback_ask_duplicate_field = {.name = "duplicate_of", .missing = "duplicate_of is required",
                                                        .wrong = "duplicate_of must be a request id such as R-12",
                                                        .bad = NULL, .low = 1, .high = UINT32_MAX};

static void feedback_ask_send_status(const feedback_ask_run *run, feedback_set_status *request, core_str_t note) {
    unsigned char *tail = NULL;
    request->note_bytes = (uint16_t)note.len;
    tail = feedback_ask_emit_feedback_set_status(run->out, request, (uint32_t)note.len);
    if (tail == NULL) return;
    feedback_ask_put_texts(tail, &(feedback_ask_texts){.first = note, .second = {NULL, 0}});
    ev_commit(run->out);
}

void feedback_ask_withdraw(const feedback_ask_run *run) {
    feedback_set_status request = {.call = *run->call, .status = FEEDBACK_STATUS_WITHDRAWN};
    core_str_t note = {NULL, 0};
    (void)args_known(run->reader, &feedback_ask_withdraw_keys);
    (void)feedback_ask_request(run, &feedback_ask_id_field, &request.request);
    (void)argtext_feedback_line(run->reader, &feedback_ask_note_field, &note);
    feedback_ask_signed_in(run);
    if (args_failing(run->reader)) {
        feedback_ask_refuse(run);
        return;
    }
    feedback_ask_send_status(run, &request, note);
}

static void feedback_ask_status_word(const feedback_ask_run *run, uint8_t *status) {
    core_str_t given = {NULL, 0};
    const feedback_ask_word *found = NULL;
    if (args_string(run->reader, &feedback_ask_word_field, &given) != ARGS_GIVEN) return;
    found = feedback_ask_word_of(given, false);
    if (found == NULL) {
        args_fail(run->reader, feedback_ask_status_text);
    } else if (found->status == FEEDBACK_STATUS_WITHDRAWN) {
        args_fail(run->reader, "status withdrawn is set with withdraw_request");
    } else {
        *status = found->status;
    }
}

static void feedback_ask_itself(args_reader *reader, uint32_t request) {
    char storage[FEEDBACK_ASK_BUILT_BYTES];
    core_buf_t text;
    (void)core_buf_init(&text, storage, sizeof storage);
    core_buf_put_str(&text, core_str_from_cstr("duplicate_of must name another request, not R-"));
    core_buf_put_u64(&text, request);
    core_buf_put_str(&text, core_str_from_cstr(" itself"));
    args_fail(reader, core_buf_cstr(&text));
}

static void feedback_ask_duplicate(const feedback_ask_run *run, feedback_set_status *request) {
    bool given = false;
    bool duplicate = request->status == FEEDBACK_STATUS_DUPLICATE;
    if (args_failing(run->reader)) return;
    given = args_value(run->reader, "duplicate_of") != NULL;
    if (duplicate && !given) {
        args_fail(run->reader, "duplicate_of is required when status is duplicate");
    } else if (!duplicate && given) {
        args_fail(run->reader, "duplicate_of is allowed only with status duplicate");
    } else if (given && feedback_ask_request(run, &feedback_ask_duplicate_field, &request->duplicate_of) == ARGS_GIVEN &&
               request->duplicate_of == request->request) {
        feedback_ask_itself(run->reader, request->request);
    }
}

void feedback_ask_status(const feedback_ask_run *run) {
    feedback_set_status request = {.call = *run->call};
    core_str_t note = {NULL, 0};
    (void)args_known(run->reader, &feedback_ask_status_keys);
    (void)feedback_ask_request(run, &feedback_ask_id_field, &request.request);
    feedback_ask_status_word(run, &request.status);
    feedback_ask_duplicate(run, &request);
    (void)argtext_feedback_line(run->reader, &feedback_ask_note_field, &note);
    feedback_ask_signed_in(run);
    if (args_failing(run->reader)) {
        feedback_ask_refuse(run);
        return;
    }
    feedback_ask_send_status(run, &request, note);
}
