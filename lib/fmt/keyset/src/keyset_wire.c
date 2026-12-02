#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/keyset/keyset.h"

static const char issuer_config_key[] = "ACCESS_ISSUER";
static const char certs_method[] = "GET";
static const char certs_path[] = "/cdn-cgi/access/certs";

enum {
    HTTP_OK = 200,
    HTTP_UNAUTHORIZED = 401,
    HTTP_FORBIDDEN = 403,
    HTTP_TOO_MANY_REQUESTS = 429,
    SCRATCH_ALIGN = 16
};

static bool build_args_ok(const keyset_config_t *config, const keyset_wanted_t *wanted, const core_buf_t *scratch,
                          const keyset_request_t *request) {
    if (config == NULL || wanted == NULL || scratch == NULL || request == NULL) {
        return false;
    }
    return config->get != NULL && wanted->operation == KEYSET_OP_FETCH;
}

static bool host_copied(core_buf_t *scratch, core_str_t host, core_str_t *copy) {
    size_t start = core_buf_len(scratch);
    core_buf_put_str(scratch, host);
    if (core_buf_overflow(scratch)) {
        return false;
    }
    *copy = (core_str_t){core_buf_str(scratch).ptr + start, host.len};
    return true;
}

bool keyset_build(const keyset_config_t *config, const keyset_wanted_t *wanted, core_buf_t *scratch,
                  keyset_request_t *request) {
    core_str_t issuer;
    core_str_t host;
    if (!build_args_ok(config, wanted, scratch, request)) {
        return false;
    }
    issuer = config->get(config->ctx, core_str_from_cstr(issuer_config_key));
    if (!keyset_issuer_host(issuer, &host) || !host_copied(scratch, host, &host)) {
        return false;
    }
    memset(request, 0, sizeof *request);
    request->method = core_str_from_cstr(certs_method);
    request->host = host;
    request->path = core_str_from_cstr(certs_path);
    return true;
}

static keyset_outcome_t outcome_of_status(uint16_t http_status) {
    if (http_status == HTTP_UNAUTHORIZED || http_status == HTTP_FORBIDDEN) {
        return KEYSET_NET_UNAUTHORIZED;
    }
    return http_status == HTTP_TOO_MANY_REQUESTS ? KEYSET_NET_LIMITED : KEYSET_NET_REFUSED;
}

static int64_t started_utc_of(const keyset_wanted_t *wanted) {
    keyset_fetch_arg_t arg;
    memcpy(&arg, wanted->arg, sizeof arg);
    return arg.started_utc;
}

static void store_kept(keyset_session_t *session, const keyset_store_t *fresh, const keyset_doc_stats_t *stats,
                       keyset_done_t *done) {
    session->store = *fresh;
    done->n_keys = (uint8_t)fresh->n_keys;
    done->n_skipped = stats->skipped;
    done->n_dropped = stats->dropped;
}

static keyset_outcome_t store_replaced(keyset_session_t *session, const keyset_answer_t *answer, core_arena_t *arena,
                                       keyset_done_t *done) {
    keyset_doc_stats_t stats;
    keyset_store_t *fresh = core_arena_alloc(arena, sizeof *fresh, _Alignof(keyset_store_t));
    void *scratch = core_arena_alloc(arena, KEYSET_SCRATCH_BYTES, SCRATCH_ALIGN);
    keyset_doc_rc_t result;
    if (fresh == NULL || scratch == NULL) {
        return KEYSET_NET_BAD_ANSWER;
    }
    result = keyset_parse_doc(answer->body, (keyset_scratch_t){scratch, KEYSET_SCRATCH_BYTES}, fresh, &stats);
    if (result != KEYSET_OK) {
        done->doc_rc = (uint8_t)result;
        return KEYSET_NET_BAD_ANSWER;
    }
    fresh->fetched_utc = started_utc_of(answer->wanted);
    store_kept(session, fresh, &stats, done);
    return KEYSET_NET_OK;
}

static bool parse_args_ok(const keyset_session_t *session, const keyset_answer_t *answer, const core_arena_t *arena) {
    if (session == NULL || answer == NULL || answer->wanted == NULL || arena == NULL) {
        return false;
    }
    return answer->wanted->operation == KEYSET_OP_FETCH;
}

keyset_outcome_t keyset_parse(keyset_session_t *session, const keyset_answer_t *answer, core_arena_t *arena,
                              uint8_t done_arg[KEYSET_DONE_ARG_BYTES]) {
    keyset_done_t done;
    keyset_outcome_t outcome;
    if (done_arg == NULL) {
        return KEYSET_NET_REFUSED;
    }
    memset(done_arg, 0, KEYSET_DONE_ARG_BYTES);
    if (!parse_args_ok(session, answer, arena)) {
        return KEYSET_NET_REFUSED;
    }
    if (answer->http_status != HTTP_OK) {
        return outcome_of_status(answer->http_status);
    }
    memset(&done, 0, sizeof done);
    outcome = store_replaced(session, answer, arena, &done);
    memcpy(done_arg, &done, sizeof done);
    return outcome;
}
