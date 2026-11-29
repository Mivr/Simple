#include <string.h>

#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static const char *const withdraw_names[] = {"id", "note"};
static const reqtool_keys_t withdraw_keys = {withdraw_names, sizeof withdraw_names / sizeof withdraw_names[0],
                                             "id and note"};
static const char *const status_names[] = {"id", "status", "duplicate_of", "note"};
static const reqtool_keys_t status_keys = {status_names, sizeof status_names / sizeof status_names[0],
                                           "id, status, duplicate_of and note"};

typedef struct {
    uint32_t id;
    uint32_t duplicate_of;
    uint8_t status;
    reqtool_text_t note;
} status_args_t;

static reqtool_result_t submit_status(const reqtool_run_t *run, const status_args_t *got) {
    requests_status_t change;
    memset(&change, 0, sizeof change);
    change.at = reqtool_now(run);
    change.request = got->id;
    change.by = reqtool_caller(run);
    change.duplicate_of = got->duplicate_of;
    change.status = got->status;
    change.note_len = (uint8_t)reqtool_copy_text(&got->note, change.note, sizeof change.note);
    return reqtool_submit(run->ctx, REQUESTS_SET_STATUS, &change, sizeof change, REQUESTS_STATUS_SET);
}

static bool read_withdraw(const reqtool_run_t *run, const json_value_t *args, status_args_t *got) {
    memset(got, 0, sizeof *got);
    got->status = REQUESTS_STATUS_WITHDRAWN;
    return reqtool_args_object(run, args, true) && reqtool_args_known(run, args, &withdraw_keys) &&
           reqtool_arg_request(run, args, "id", true, &got->id) &&
           reqtool_arg_text(run, args, &reqtool_note_rule, false, &got->note) && reqtool_signed_in(run);
}

bool reqtool_withdraw_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    reqtool_run_t run = reqtool_start(ctx, text, is_error);
    status_args_t got;
    reqtool_result_t result;
    if (!read_withdraw(&run, args, &got)) return reqtool_finish(&run);
    result = submit_status(&run, &got);
    if (result.outcome != REQTOOL_STORED) {
        reqtool_put_failure(&run, &result, 0);
        return reqtool_finish(&run);
    }
    reqtool_put(text, "Withdrawn ");
    reqtool_put_id(text, got.id);
    reqtool_put(text, ".\n");
    reqtool_put_line(&run, got.id);
    return reqtool_finish(&run);
}

static bool read_status_word(const reqtool_run_t *run, const json_value_t *args, status_args_t *got) {
    const json_value_t *value = json_obj_get(args, core_str_from_cstr("status"));
    reqtool_status_word_t found;
    core_str_t word;
    if (value == NULL) return reqtool_fail(run, "status is required");
    if (!json_get_str(value, &word) || !reqtool_find_status(word, false, &found)) {
        return reqtool_fail(run, "status must be one of idea, reported, accepted, confirmed, planned, in_progress, "
                                 "implemented, fixed, declined, duplicate");
    }
    if (found.status == REQUESTS_STATUS_WITHDRAWN) {
        return reqtool_fail(run, "status withdrawn is set with withdraw_request");
    }
    got->status = found.status;
    return true;
}

static bool read_duplicate(const reqtool_run_t *run, const json_value_t *args, status_args_t *got) {
    bool given = reqtool_given(args, "duplicate_of");
    bool duplicate = got->status == REQUESTS_STATUS_DUPLICATE;
    if (duplicate && !given) return reqtool_fail(run, "duplicate_of is required when status is duplicate");
    if (!duplicate && given) return reqtool_fail(run, "duplicate_of is allowed only with status duplicate");
    if (!given) return true;
    if (!reqtool_arg_request(run, args, "duplicate_of", true, &got->duplicate_of)) return false;
    if (got->duplicate_of != got->id) return true;
    reqtool_put(run->text, "duplicate_of must name another request, not ");
    reqtool_put_id(run->text, got->id);
    return reqtool_fail(run, " itself");
}

static bool read_set(const reqtool_run_t *run, const json_value_t *args, status_args_t *got) {
    memset(got, 0, sizeof *got);
    return reqtool_args_object(run, args, true) && reqtool_args_known(run, args, &status_keys) &&
           reqtool_arg_request(run, args, "id", true, &got->id) && read_status_word(run, args, got) &&
           read_duplicate(run, args, got) && reqtool_arg_text(run, args, &reqtool_note_rule, false, &got->note) &&
           reqtool_signed_in(run);
}

static void answer_moved(const reqtool_run_t *run, uint32_t id) {
    const requests_entry_t *entry = requests_get(run->ctx->requests, id);
    reqtool_put(run->text, "Status of ");
    reqtool_put_id(run->text, id);
    reqtool_put(run->text, ": ");
    reqtool_put(run->text, reqtool_status_word(entry->kind, entry->prev_status));
    reqtool_put(run->text, " -> ");
    reqtool_put_status_of(run, entry);
    reqtool_put(run->text, ".\n");
    reqtool_put_line(run, id);
}

bool reqtool_set_request_status(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    reqtool_run_t run = reqtool_start(ctx, text, is_error);
    status_args_t got;
    reqtool_result_t result;
    if (!read_set(&run, args, &got)) return reqtool_finish(&run);
    result = submit_status(&run, &got);
    if (result.outcome == REQTOOL_STORED) answer_moved(&run, got.id);
    else reqtool_put_failure(&run, &result, got.duplicate_of);
    return reqtool_finish(&run);
}
