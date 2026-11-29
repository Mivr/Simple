#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/club/access/keywire/keywire.h"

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

static bool build_args_ok(const void *session, const club_config_t *config, const club_slices_t *slices,
                          const club_net_wanted_t *wanted, const core_buf_t *scratch, const club_request_t *request) {
    if (session == NULL || config == NULL || slices == NULL || wanted == NULL || scratch == NULL || request == NULL) {
        return false;
    }
    return config->get != NULL && wanted->op == KEYWIRE_OP_FETCH;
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

bool keywire_build(void *session, const club_config_t *config, const club_slices_t *slices,
                   const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    core_str_t issuer;
    core_str_t host;
    if (!build_args_ok(session, config, slices, wanted, scratch, request)) {
        return false;
    }
    issuer = config->get(config->ctx, core_str_from_cstr(issuer_config_key));
    if (!keywire_issuer_host(issuer, &host) || !host_copied(scratch, host, &host)) {
        return false;
    }
    memset(request, 0, sizeof *request);
    request->method = core_str_from_cstr(certs_method);
    request->host = host;
    request->path = core_str_from_cstr(certs_path);
    return true;
}

static club_net_outcome_t outcome_of_status(uint16_t http_status) {
    if (http_status == HTTP_UNAUTHORIZED || http_status == HTTP_FORBIDDEN) {
        return CLUB_NET_UNAUTHORIZED;
    }
    return http_status == HTTP_TOO_MANY_REQUESTS ? CLUB_NET_LIMITED : CLUB_NET_REFUSED;
}

static int64_t started_utc_of(const club_net_wanted_t *wanted) {
    keywire_fetch_arg_t arg;
    memcpy(&arg, wanted->arg, sizeof arg);
    return arg.started_utc;
}

static club_net_outcome_t store_replaced(keywire_session_t *session, const club_net_wanted_t *wanted,
                                         core_str_t body, core_arena_t *arena, keywire_done_t *done) {
    keywire_doc_stats_t stats;
    keywire_store_t *fresh = core_arena_alloc(arena, sizeof *fresh, _Alignof(keywire_store_t));
    void *scratch = core_arena_alloc(arena, KEYWIRE_SCRATCH_BYTES, SCRATCH_ALIGN);
    keywire_doc_rc_t rc;
    if (fresh == NULL || scratch == NULL) {
        return CLUB_NET_BAD_ANSWER;
    }
    rc = keywire_parse_doc(body, scratch, KEYWIRE_SCRATCH_BYTES, fresh, &stats);
    if (rc != KEYWIRE_OK) {
        done->doc_rc = (uint8_t)rc;
        return CLUB_NET_BAD_ANSWER;
    }
    fresh->fetched_utc = started_utc_of(wanted);
    session->store = *fresh;
    done->n_keys = (uint8_t)fresh->n_keys;
    done->n_skipped = stats.skipped;
    done->n_dropped = stats.dropped;
    return CLUB_NET_OK;
}

club_net_outcome_t keywire_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status,
                                 core_str_t body, core_arena_t *arena, const club_commands_t *out,
                                 uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    keywire_done_t done;
    club_net_outcome_t outcome;
    if (done_arg == NULL) {
        return CLUB_NET_REFUSED;
    }
    memset(done_arg, 0, CLUB_NET_DONE_ARG_BYTES);
    if (session == NULL || wanted == NULL || arena == NULL || out == NULL || wanted->op != KEYWIRE_OP_FETCH) {
        return CLUB_NET_REFUSED;
    }
    if (http_status != HTTP_OK) {
        return outcome_of_status(http_status);
    }
    memset(&done, 0, sizeof done);
    outcome = store_replaced(session, wanted, body, arena, &done);
    memcpy(done_arg, &done, sizeof done);
    return outcome;
}
