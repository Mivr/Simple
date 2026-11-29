#include <string.h>

#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static const char *const list_names[] = {"status", "kind", "mine", "offset"};
static const reqtool_keys_t list_keys = {list_names, sizeof list_names / sizeof list_names[0],
                                         "status, kind, mine and offset"};

typedef struct {
    requests_filter_t filter;
    const char *status_word;
    const char *kind_word;
    bool mine;
    int64_t offset;
    size_t total;
} list_query_t;

static bool read_status(const reqtool_run_t *run, const json_value_t *args, list_query_t *query) {
    const json_value_t *value = json_obj_get(args, core_str_from_cstr("status"));
    reqtool_status_word_t found;
    core_str_t word;
    if (value == NULL) return true;
    if (!json_get_str(value, &word) || !reqtool_find_status(word, true, &found)) {
        return reqtool_fail(run, "status must be open or one of idea, reported, accepted, confirmed, planned, "
                                 "in_progress, implemented, fixed, declined, duplicate, withdrawn");
    }
    query->status_word = found.word;
    query->filter.statuses =
        found.status == REQTOOL_OPEN_WORD ? (uint16_t)REQUESTS_OPEN_STATUSES : (uint16_t)(1u << found.status);
    return true;
}

static bool read_kind(const reqtool_run_t *run, const json_value_t *args, list_query_t *query) {
    const json_value_t *value = json_obj_get(args, core_str_from_cstr("kind"));
    core_str_t word;
    if (value == NULL) return true;
    if (!json_get_str(value, &word) || !reqtool_find_kind(word, &query->filter.kind)) {
        return reqtool_fail(run, "kind must be feature or bug");
    }
    query->kind_word = reqtool_kind_word(query->filter.kind);
    return true;
}

static bool read_mine(const reqtool_run_t *run, const json_value_t *args, list_query_t *query) {
    if (!reqtool_arg_bool(run, args, "mine", &query->mine)) return false;
    if (!query->mine) return true;
    if (reqtool_caller(run) == 0) return reqtool_fail(run, "mine needs a signed-in person");
    query->filter.author = reqtool_caller(run);
    return true;
}

static bool read_offset(const reqtool_run_t *run, const json_value_t *args, list_query_t *query) {
    int64_t highest;
    requests_list(run->ctx->requests, &query->filter, 0, NULL, 0, &query->total);
    highest = query->total > 0 ? (int64_t)query->total - 1 : 0;
    return reqtool_arg_range(run, args, "offset", 0, highest, &query->offset);
}

static bool read_list(const reqtool_run_t *run, const json_value_t *args, list_query_t *query) {
    memset(query, 0, sizeof *query);
    query->status_word = "any";
    query->kind_word = "any";
    return reqtool_args_object(run, args, false) && reqtool_args_known(run, args, &list_keys) &&
           read_status(run, args, query) && read_kind(run, args, query) && read_mine(run, args, query) &&
           read_offset(run, args, query);
}

static void put_first_line(const reqtool_run_t *run, const list_query_t *query, size_t shown) {
    reqtool_put_count(run->text, query->total, "request matches", "requests match");
    reqtool_put(run->text, " status=");
    reqtool_put(run->text, query->status_word);
    reqtool_put(run->text, " kind=");
    reqtool_put(run->text, query->kind_word);
    reqtool_put(run->text, query->mine ? " author=you" : " author=anyone");
    if (shown == 0) {
        reqtool_put(run->text, ".\n");
        return;
    }
    reqtool_put(run->text, "; showing ");
    reqtool_put_number(run->text, (uint64_t)query->offset + 1);
    reqtool_put(run->text, "-");
    reqtool_put_number(run->text, (uint64_t)query->offset + shown);
    reqtool_put(run->text, ", latest status change first.\n");
}

static void put_more(const reqtool_run_t *run, const list_query_t *query, size_t shown) {
    size_t next = (size_t)query->offset + shown;
    if (shown == 0 || next >= query->total) return;
    reqtool_put_count(run->text, query->total - next, "more request", "more requests");
    reqtool_put(run->text, " not shown; call list_requests with offset ");
    reqtool_put_number(run->text, next);
    reqtool_put(run->text, query->total - next == 1 ? " and the same filters to see it.\n"
                                                    : " and the same filters to see them.\n");
}

bool reqtool_list_requests(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    reqtool_run_t run = reqtool_start(ctx, text, is_error);
    list_query_t query;
    uint32_t ids[REQTOOL_PAGE];
    size_t shown, at;
    if (!read_list(&run, args, &query)) return reqtool_finish(&run);
    shown = requests_list(run.ctx->requests, &query.filter, (size_t)query.offset, ids, REQTOOL_PAGE, NULL);
    put_first_line(&run, &query, shown);
    for (at = 0; at < shown; at++) reqtool_put_line(&run, ids[at]);
    put_more(&run, &query, shown);
    return reqtool_finish(&run);
}
