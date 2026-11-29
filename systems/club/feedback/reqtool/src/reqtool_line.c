#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static bool recent(const reqtool_run_t *run, int64_t utc) {
    return utc >= reqtool_now(run) - REQTOOL_RECENT_S;
}

static bool text_complete(const reqtool_ctx_t *ctx, uint32_t id) {
    return requests_title_complete(ctx->requests, id) && requests_body_complete(ctx->bodies, id);
}

void reqtool_put_status_of(const reqtool_run_t *run, const requests_entry_t *entry) {
    reqtool_put(run->text, reqtool_status_word(entry->kind, entry->status));
    if (entry->status != REQUESTS_STATUS_DUPLICATE || entry->duplicate_of == 0) return;
    reqtool_put(run->text, " of ");
    reqtool_put_id(run->text, entry->duplicate_of);
}

static void put_state(const reqtool_run_t *run, uint32_t id, const requests_entry_t *entry) {
    reqtool_put_id(run->text, id);
    reqtool_put(run->text, " ");
    reqtool_put(run->text, reqtool_kind_word(entry->kind));
    reqtool_put(run->text, " ");
    reqtool_put_status_of(run, entry);
    reqtool_put(run->text, " since ");
    reqtool_put_date(run->text, entry->changed_utc);
    if (entry->prev_status == 0) return;
    reqtool_put(run->text, " (was ");
    reqtool_put(run->text, reqtool_status_word(entry->kind, entry->prev_status));
    reqtool_put(run->text, ")");
}

static void put_marks(const reqtool_run_t *run, uint32_t id, const requests_entry_t *entry) {
    if (recent(run, entry->created_utc)) reqtool_put(run->text, " NEW");
    if (entry->prev_status != 0 && recent(run, entry->changed_utc)) reqtool_put(run->text, " MOVED");
    if (!text_complete(run->ctx, id)) reqtool_put(run->text, " INCOMPLETE");
}

static void put_title(const reqtool_run_t *run, uint32_t id) {
    if (!requests_title_complete(run->ctx->requests, id)) {
        reqtool_put(run->text, "(title not fully received)");
        return;
    }
    core_buf_put_str(run->text, requests_title(run->ctx->requests, id));
}

static void put_comment_count(const reqtool_run_t *run, const requests_entry_t *entry) {
    if (entry->n_comments == 0) {
        reqtool_put(run->text, "no comments");
        return;
    }
    reqtool_put_count(run->text, entry->n_comments, "comment", "comments");
    reqtool_put(run->text, ", last ");
    reqtool_put_date(run->text, entry->commented_utc);
}

void reqtool_put_line(const reqtool_run_t *run, uint32_t id) {
    const requests_entry_t *entry = requests_get(run->ctx->requests, id);
    if (entry == NULL) return;
    put_state(run, id, entry);
    put_marks(run, id, entry);
    reqtool_put(run->text, ": ");
    put_title(run, id);
    reqtool_put(run->text, " | by ");
    reqtool_put_name(run, entry->author);
    reqtool_put(run->text, " on ");
    reqtool_put_date(run->text, entry->created_utc);
    reqtool_put(run->text, " | ");
    put_comment_count(run, entry);
    reqtool_put(run->text, "\n");
}
