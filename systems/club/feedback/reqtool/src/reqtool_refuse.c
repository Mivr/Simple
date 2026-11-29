#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static void put_full(core_buf_t *text, const char *before, uint64_t cap, const char *after) {
    reqtool_put(text, before);
    reqtool_put_number(text, cap);
    reqtool_put(text, after);
}

static void put_not_author(const reqtool_run_t *run, uint32_t id, const requests_entry_t *entry) {
    reqtool_put(run->text, "only the author of ");
    reqtool_put_id(run->text, id);
    reqtool_put(run->text, ", ");
    reqtool_put_name(run, entry->author);
    reqtool_put(run->text, ", can edit or withdraw it; you can comment on it instead.");
}

static void put_closed(const reqtool_run_t *run, uint32_t id, const requests_entry_t *entry) {
    reqtool_put_id(run->text, id);
    reqtool_put(run->text, " is ");
    reqtool_put_status_of(run, entry);
    reqtool_put(run->text, "; it can be edited or withdrawn only while it is open.");
}

static void put_withdrawn(const reqtool_run_t *run, uint32_t id, const requests_entry_t *entry) {
    reqtool_put_id(run->text, id);
    reqtool_put(run->text, " was withdrawn by its author, ");
    reqtool_put_name(run, entry->author);
    reqtool_put(run->text, "; only the author can reopen it.");
}

static void put_same(const reqtool_run_t *run, uint32_t id, const requests_entry_t *entry) {
    reqtool_put_id(run->text, id);
    reqtool_put(run->text, " is already ");
    reqtool_put_status_of(run, entry);
    reqtool_put(run->text, ".");
}

static void put_bad_duplicate(const reqtool_run_t *run, uint32_t duplicate_of) {
    const requests_entry_t *original = requests_get(run->ctx->requests, duplicate_of);
    uint32_t again = original == NULL ? 0 : original->duplicate_of;
    reqtool_put_id(run->text, duplicate_of);
    reqtool_put(run->text, " is itself a duplicate of ");
    reqtool_put_id(run->text, again);
    reqtool_put(run->text, "; name ");
    reqtool_put_id(run->text, again);
    reqtool_put(run->text, " as duplicate_of instead.");
}

static void put_fault(core_buf_t *text, uint8_t reason) {
    reqtool_put(text, "the server refused the command (reason ");
    reqtool_put_number(text, reason);
    reqtool_put(text, "); nothing was changed. This is a fault of the server: report it with report_bug.");
}

static bool put_store_reason(core_buf_t *text, uint8_t reason) {
    switch (reason) {
    case REQUESTS_REJECT_FULL:
        put_full(text, "the list of requests is full (", REQUESTS_CAP,
                 " requests); nothing was added. Tell the operator.");
        return true;
    case REQUESTS_REJECT_COMMENTS_FULL:
        put_full(text, "there is no room for more comments (", REQUESTS_COMMENTS_CAP,
                 " in all); the comment was not added. Tell the operator.");
        return true;
    case REQUESTS_REJECT_CHANGES_FULL:
        put_full(text, "there is no room for more status changes and edits (", REQUESTS_CHANGES_CAP,
                 " in all); nothing was changed. Tell the operator.");
        return true;
    default:
        return false;
    }
}

static bool put_request_reason(const reqtool_run_t *run, const requests_rejected_t *rejected, uint32_t duplicate_of) {
    const requests_entry_t *entry = requests_get(run->ctx->requests, rejected->subject);
    if (rejected->reason == REQUESTS_REJECT_BAD_DUPLICATE) {
        put_bad_duplicate(run, duplicate_of);
        return true;
    }
    if (entry == NULL) return false;
    switch (rejected->reason) {
    case REQUESTS_REJECT_NOT_AUTHOR:
        put_not_author(run, rejected->subject, entry);
        return true;
    case REQUESTS_REJECT_CLOSED:
        put_closed(run, rejected->subject, entry);
        return true;
    case REQUESTS_REJECT_WITHDRAWN:
        put_withdrawn(run, rejected->subject, entry);
        return true;
    case REQUESTS_REJECT_SAME_STATUS:
        put_same(run, rejected->subject, entry);
        return true;
    default:
        return false;
    }
}

void reqtool_put_refusal(const reqtool_run_t *run, const requests_rejected_t *rejected, uint32_t duplicate_of) {
    reqtool_put(run->text, "Refused: ");
    if (!put_store_reason(run->text, rejected->reason) && !put_request_reason(run, rejected, duplicate_of)) {
        put_fault(run->text, rejected->reason);
    }
    reqtool_put(run->text, "\n");
    reqtool_put_line(run, rejected->subject);
    *run->is_error = true;
}

void reqtool_put_not_stored(const reqtool_run_t *run) {
    reqtool_fail(run, "the server could not store the change; nothing was changed");
}

void reqtool_put_failure(const reqtool_run_t *run, const reqtool_result_t *result, uint32_t duplicate_of) {
    if (result->outcome == REQTOOL_REFUSED) reqtool_put_refusal(run, &result->rejected, duplicate_of);
    else reqtool_put_not_stored(run);
}
