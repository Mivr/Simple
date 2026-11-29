#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static const char comment_missing[] = "(comment text not fully received)";

static void put_who_and_when(const reqtool_run_t *run, int64_t at, uint32_t person) {
    reqtool_put(run->text, "- ");
    reqtool_put_time(run->text, at);
    reqtool_put(run->text, " ");
    reqtool_put_name(run, person);
    reqtool_put(run->text, ": ");
}

static void put_edit(core_buf_t *text, uint8_t edits) {
    reqtool_put(text, "edited ");
    if (edits == (REQUESTS_EDITS_TITLE | REQUESTS_EDITS_BODY)) reqtool_put(text, "the title and the body");
    else reqtool_put(text, edits == REQUESTS_EDITS_TITLE ? "the title" : "the body");
}

static void put_move(core_buf_t *text, uint8_t kind, const requests_change_t *change) {
    size_t note_len = change->note_len < REQUESTS_NOTE_MAX ? change->note_len : REQUESTS_NOTE_MAX;
    reqtool_put(text, reqtool_status_word(kind, change->from));
    reqtool_put(text, " -> ");
    reqtool_put(text, reqtool_status_word(kind, change->status));
    if (change->status == REQUESTS_STATUS_DUPLICATE && change->duplicate_of != 0) {
        reqtool_put(text, " of ");
        reqtool_put_id(text, change->duplicate_of);
    }
    if (note_len == 0) return;
    reqtool_put(text, "; note: ");
    core_buf_put(text, change->note, note_len);
}

static void put_change(const reqtool_run_t *run, uint8_t kind, const requests_change_t *change) {
    put_who_and_when(run, change->at, change->by);
    if (change->edits != 0) put_edit(run->text, change->edits);
    else put_move(run->text, kind, change);
    reqtool_put(run->text, "\n");
}

void reqtool_put_history(const reqtool_run_t *run, uint32_t id) {
    const requests_entry_t *entry = requests_get(run->ctx->requests, id);
    const requests_change_t *changes[REQTOOL_CHANGES_SHOWN];
    size_t total = 0, skip, shown, at;
    requests_changes(run->ctx->history, id, 0, NULL, 0, &total);
    skip = total > REQTOOL_CHANGES_SHOWN ? total - REQTOOL_CHANGES_SHOWN : 0;
    shown = requests_changes(run->ctx->history, id, skip, changes, REQTOOL_CHANGES_SHOWN, NULL);
    reqtool_put(run->text, "History (");
    reqtool_put_number(run->text, 1 + total);
    reqtool_put(run->text, "):\n");
    put_who_and_when(run, entry->created_utc, entry->author);
    reqtool_put(run->text, "created as ");
    reqtool_put(run->text, reqtool_status_word(entry->kind, REQUESTS_STATUS_NEW));
    reqtool_put(run->text, "\n");
    if (skip > 0) {
        reqtool_put(run->text, "- (");
        reqtool_put_count(run->text, skip, "earlier change", "earlier changes");
        reqtool_put(run->text, " not shown)\n");
    }
    for (at = 0; at < shown; at++) put_change(run, entry->kind, changes[at]);
}

size_t reqtool_comment_total(const reqtool_ctx_t *ctx, uint32_t id) {
    size_t total = 0;
    requests_comments_of(ctx->comments, id, 0, NULL, 0, &total);
    return total;
}

static size_t comment_bytes(const reqtool_run_t *run, const requests_comment_entry_t *comment) {
    size_t text_bytes = requests_comment_complete(comment) ? reqtool_indented_bytes(requests_comment_text(comment))
                                                           : sizeof comment_missing - 1;
    return 2 + REQTOOL_TIME_BYTES + 1 + reqtool_name_bytes(run, comment->author) + 2 + text_bytes + 1;
}

static size_t room_left(const reqtool_run_t *run) {
    size_t used = core_buf_len(run->text) + REQTOOL_LAST_LINE_RESERVE;
    return used < REQTOOL_TEXT_BUDGET ? REQTOOL_TEXT_BUDGET - used : 0;
}

static size_t fitting(const reqtool_run_t *run, const requests_comment_entry_t *const *window, size_t got) {
    size_t room = room_left(run), used = 0, fit = 0;
    while (fit < got) {
        size_t bytes = comment_bytes(run, window[got - 1 - fit]);
        if (used > 0 && used + bytes > room) break;
        used += bytes;
        fit++;
    }
    return fit;
}

static void put_comment(const reqtool_run_t *run, const requests_comment_entry_t *comment) {
    put_who_and_when(run, comment->at, comment->author);
    if (requests_comment_complete(comment)) reqtool_put_indented(run->text, requests_comment_text(comment));
    else reqtool_put(run->text, comment_missing);
    reqtool_put(run->text, "\n");
}

static void put_range(core_buf_t *text, size_t first, size_t newest, size_t total) {
    reqtool_put(text, "Comments ");
    reqtool_put_number(text, first);
    reqtool_put(text, "-");
    reqtool_put_number(text, newest);
    reqtool_put(text, " of ");
    reqtool_put_number(text, total);
    reqtool_put(text, ", oldest first:\n");
}

static void put_earlier(core_buf_t *text, size_t first) {
    size_t earlier = first - 1;
    if (earlier == 0) return;
    reqtool_put_count(text, earlier, "earlier comment", "earlier comments");
    reqtool_put(text, " not shown; call get_request with comments_from ");
    reqtool_put_number(text, earlier);
    reqtool_put(text, earlier == 1 ? " to see it.\n" : " to see them.\n");
}

void reqtool_put_comments(const reqtool_run_t *run, uint32_t id, size_t newest) {
    const requests_comment_entry_t *window[REQTOOL_COMMENTS_PAGE];
    size_t total = reqtool_comment_total(run->ctx, id), lowest, got, fit, at;
    if (total == 0) {
        reqtool_put(run->text, "Comments: none\n");
        return;
    }
    if (newest == 0 || newest > total) newest = total;
    lowest = newest > REQTOOL_COMMENTS_PAGE ? newest - REQTOOL_COMMENTS_PAGE + 1 : 1;
    got = requests_comments_of(run->ctx->comments, id, lowest - 1, window, newest - lowest + 1, NULL);
    fit = fitting(run, window, got);
    put_range(run->text, newest + 1 - fit, newest, total);
    for (at = got - fit; at < got; at++) put_comment(run, window[at]);
    put_earlier(run->text, newest + 1 - fit);
}
