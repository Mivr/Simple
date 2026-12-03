#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/signin/fetch/src/signin_fetch_rules.h"

static const char issuer_key[] = "ACCESS_ISSUER";
static const char https_prefix[] = "https://";

static const uint8_t driver_outcomes[SIGNIN_FETCH_DRIVER_OUTCOMES] = {
    OUTCALL_OUTCOME_OK,         OUTCALL_OUTCOME_UNREACHABLE,    OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_TIMEOUT,
    OUTCALL_OUTCOME_TOO_LARGE,  OUTCALL_OUTCOME_BAD_ANSWER,     OUTCALL_OUTCOME_NOT_CONFIGURED,
    OUTCALL_OUTCOME_LIMITED,    OUTCALL_OUTCOME_TOO_LARGE,      OUTCALL_OUTCOME_UNKNOWN};

uint8_t signin_fetch_driver_outcome(uint8_t driver_outcome) {
    if (driver_outcome >= SIGNIN_FETCH_DRIVER_OUTCOMES) return OUTCALL_OUTCOME_UNKNOWN;
    return driver_outcomes[driver_outcome];
}

uint8_t signin_fetch_known_outcome(uint8_t outcome) {
    return outcome > SIGNIN_OUTCOME_MAX ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : outcome;
}

static uint8_t reason_shown(uint8_t reason) {
    return reason >= SIGNIN_SCHEDULE && reason <= SIGNIN_MANUAL ? reason : (uint8_t)SIGNIN_SCHEDULE;
}

signin_fetch_status signin_fetch_ended_of(const signin_pace *pace, const outcall_done *done) {
    signin_fetch_status ended;
    keyset_done_t result;
    memset(&ended, 0, sizeof ended);
    memcpy(&result, done->done_arg, sizeof result);
    ended.call = done->call;
    ended.phase = SIGNIN_ENDED;
    ended.reason = reason_shown(pace->reason);
    ended.outcome = signin_fetch_known_outcome(done->outcome);
    ended.keys = result.n_keys <= SIGNIN_KEY_COUNT_MAX ? result.n_keys : 0u;
    ended.skipped = result.n_skipped;
    ended.dropped = result.n_dropped;
    ended.http_status = done->http_status <= SIGNIN_STATUS_MAX ? done->http_status : 0u;
    ended.retry_after_s = done->retry_after_s < SIGNIN_RETRY_AFTER_MAX ? done->retry_after_s : SIGNIN_RETRY_AFTER_MAX;
    return ended;
}

static core_str_t issuer_of(void *context, core_str_t key) {
    if (!core_str_eq(key, core_str_from_cstr(issuer_key))) return (core_str_t){"", 0};
    return *(const core_str_t *)context;
}

static core_str_t issuer_written(const signin_pace *pace, unsigned char *scratch) {
    char *issuer = (char *)scratch + SIGNIN_FETCH_ISSUER_AT;
    uint32_t host_bytes = signin_pace_issuer_shown(pace);
    memcpy(issuer, https_prefix, SIGNIN_FETCH_HTTPS_PREFIX_BYTES);
    memcpy(issuer + SIGNIN_FETCH_HTTPS_PREFIX_BYTES, pace->issuer, host_bytes);
    return (core_str_t){issuer, SIGNIN_FETCH_HTTPS_PREFIX_BYTES + host_bytes};
}

static void fixed_of(const outcall_go *sent, signin_fetch_wire *wire) {
    outcall_request *fixed = &wire->fixed;
    memset(fixed, 0, sizeof *fixed);
    fixed->starts = sent->starts;
    fixed->start_by_us = sent->start_by_us;
    fixed->deadline_us = sent->deadline_us;
    fixed->budget_ms = sent->budget_ms <= OUTCALL_BUDGET_MAX_MS ? sent->budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = SIGNIN_FETCH_ANSWER_MAX;
    fixed->method_bytes = (uint16_t)wire->wire.method.len;
    fixed->host_bytes = (uint16_t)wire->wire.host.len;
    fixed->path_bytes = (uint16_t)wire->wire.path.len;
}

static bool wire_fits(const keyset_request_t *request) {
    if (request->method.len == 0u || request->method.len > SIGNIN_FETCH_METHOD_MAX) return false;
    if (request->host.len == 0u || request->host.len > SIGNIN_HOST_MAX) return false;
    if (request->path.len > UINT16_MAX) return false;
    return request->content_type.len + request->authorization.len + request->body.len == 0u;
}

static bool path_templated(unsigned char *scratch, signin_fetch_wire *wire) {
    size_t room_at = (size_t)(wire->wire.host.ptr + wire->wire.host.len - (const char *)scratch);
    core_buf_t room;
    cred_writer writer;
    memset(&writer, 0, sizeof writer);
    writer.out = &room;
    if (!core_buf_init(&room, (char *)scratch + room_at, SIGNIN_FETCH_SCRATCH_BYTES - room_at)) return false;
    cred_put_literal(&writer, wire->wire.path);
    if (core_buf_overflow(&room)) return false;
    wire->wire.path = core_buf_str(&room);
    return true;
}

bool signin_fetch_wire_of(const signin_pace *pace, const outcall_go *sent, unsigned char *scratch,
                          signin_fetch_wire *wire) {
    core_str_t issuer = issuer_written(pace, scratch);
    keyset_config_t config = {.ctx = &issuer, .get = issuer_of};
    keyset_wanted_t wanted;
    core_buf_t build;
    memset(&wanted, 0, sizeof wanted);
    wanted.operation = sent->operation;
    memcpy(wanted.arg, sent->arg, sizeof wanted.arg);
    if (!core_buf_init(&build, (char *)scratch + SIGNIN_FETCH_BUILD_AT, SIGNIN_FETCH_BUILD_BYTES)) return false;
    if (!keyset_build(&config, &wanted, &build, &wire->wire) || !wire_fits(&wire->wire)) return false;
    if (!path_templated(scratch, wire)) return false;
    fixed_of(sent, wire);
    return true;
}

uint8_t signin_fetch_read_answer(unsigned char *scratch, core_str_t body, uint16_t status, uint8_t *done_arg) {
    keyset_wanted_t wanted;
    keyset_answer_t answer = {.wanted = &wanted, .body = body, .http_status = status};
    core_arena_t arena;
    memset(&wanted, 0, sizeof wanted);
    wanted.operation = KEYSET_OP_FETCH;
    if (!core_arena_init(&arena, scratch + SIGNIN_FETCH_ARENA_AT, SIGNIN_FETCH_ARENA_BYTES)) {
        memset(done_arg, 0, KEYSET_DONE_ARG_BYTES);
        return OUTCALL_OUTCOME_BAD_ANSWER;
    }
    return (uint8_t)keyset_parse((keyset_session_t *)(void *)(scratch + SIGNIN_FETCH_SESSION_AT), &answer, &arena,
                                 done_arg);
}
