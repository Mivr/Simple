#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static const char *const get_names[] = {"id", "comments_from"};
static const reqtool_keys_t get_keys = {get_names, sizeof get_names / sizeof get_names[0], "id and comments_from"};

static bool read_get(const reqtool_run_t *run, const json_value_t *args, uint32_t *id, size_t *newest) {
    size_t total;
    int64_t from;
    if (!reqtool_args_object(run, args, true) || !reqtool_args_known(run, args, &get_keys) ||
        !reqtool_arg_request(run, args, "id", true, id)) {
        return false;
    }
    total = reqtool_comment_total(run->ctx, *id);
    from = (int64_t)total;
    if (!reqtool_arg_range(run, args, "comments_from", 1, total > 0 ? (int64_t)total : 1, &from)) return false;
    *newest = (size_t)from;
    return true;
}

static void put_title_line(const reqtool_run_t *run, uint32_t id, const requests_entry_t *entry) {
    reqtool_put_id(run->text, id);
    reqtool_put(run->text, " ");
    reqtool_put(run->text, reqtool_kind_word(entry->kind));
    reqtool_put(run->text, ": ");
    if (requests_title_complete(run->ctx->requests, id)) {
        core_buf_put_str(run->text, requests_title(run->ctx->requests, id));
    } else {
        reqtool_put(run->text, "(title not fully received)");
    }
    reqtool_put(run->text, "\n");
}

static void put_original_status(const reqtool_run_t *run, const requests_entry_t *entry) {
    const requests_entry_t *original = requests_get(run->ctx->requests, entry->duplicate_of);
    if (entry->status != REQUESTS_STATUS_DUPLICATE || original == NULL) return;
    reqtool_put(run->text, " (now ");
    reqtool_put_status_of(run, original);
    reqtool_put(run->text, ")");
}

static void put_status_line(const reqtool_run_t *run, const requests_entry_t *entry) {
    reqtool_put(run->text, "Status: ");
    reqtool_put_status_of(run, entry);
    put_original_status(run, entry);
    reqtool_put(run->text, " since ");
    reqtool_put_time(run->text, entry->changed_utc);
    reqtool_put(run->text, ", set by ");
    reqtool_put_name(run, entry->changed_by);
    reqtool_put(run->text, "\n");
}

static void put_author_line(const reqtool_run_t *run, const requests_entry_t *entry) {
    reqtool_put(run->text, "Author: ");
    reqtool_put_name(run, entry->author);
    reqtool_put(run->text, ", created ");
    reqtool_put_time(run->text, entry->created_utc);
    if (entry->edited_utc != 0) {
        reqtool_put(run->text, ", last edited ");
        reqtool_put_time(run->text, entry->edited_utc);
    }
    reqtool_put(run->text, "\n");
}

static void put_incomplete_line(const reqtool_run_t *run, uint32_t id) {
    bool title = requests_title_complete(run->ctx->requests, id);
    bool body = requests_body_complete(run->ctx->bodies, id);
    if (title && body) return;
    reqtool_put(run->text, "INCOMPLETE: the ");
    if (!title && !body) {
        reqtool_put(run->text, "title and the body were not fully received; the author can send them again");
    } else {
        reqtool_put(run->text, title ? "body" : "title");
        reqtool_put(run->text, " was not fully received; the author can send it again");
    }
    reqtool_put(run->text, " with edit_request.\n");
}

static void put_body(const reqtool_run_t *run, uint32_t id) {
    core_str_t body = requests_body(run->ctx->bodies, id);
    if (!requests_body_complete(run->ctx->bodies, id)) {
        reqtool_put(run->text, "Body: not fully received\n");
    } else if (body.len == 0) {
        reqtool_put(run->text, "Body: none\n");
    } else {
        reqtool_put(run->text, "Body:\n  ");
        reqtool_put_indented(run->text, body);
        reqtool_put(run->text, "\n");
    }
}

bool reqtool_get_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    reqtool_run_t run = reqtool_start(ctx, text, is_error);
    const requests_entry_t *entry;
    uint32_t id;
    size_t newest;
    if (!read_get(&run, args, &id, &newest)) return reqtool_finish(&run);
    entry = requests_get(run.ctx->requests, id);
    put_title_line(&run, id, entry);
    put_status_line(&run, entry);
    put_author_line(&run, entry);
    put_incomplete_line(&run, id);
    put_body(&run, id);
    reqtool_put_history(&run, id);
    reqtool_put_comments(&run, id, newest);
    return reqtool_finish(&run);
}
