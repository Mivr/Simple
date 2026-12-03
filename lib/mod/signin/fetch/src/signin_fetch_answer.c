#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/fetch/src/signin_fetch_glue.h"
#include "lib/mod/signin/fetch/src/signin_fetch_rules.h"

static core_str_t body_of(const ev_view *view, const outcall_answered *event) {
    uint32_t bytes = 0;
    const unsigned char *body;
    if (event->in_blob != 0u) {
        body = ev_view_blob(view, event->blob_hash, &bytes);
        return body == NULL ? (core_str_t){"", 0} : (core_str_t){(const char *)body, bytes};
    }
    body = ev_view_tail(view, &bytes);
    if (body == NULL || event->body_bytes > bytes) return (core_str_t){"", 0};
    return (core_str_t){(const char *)body, event->body_bytes};
}

static outcall_result result_of(const outcall_answered *event) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = event->go_seq;
    result.retry_after_s =
        event->retry_after_s < SIGNIN_RETRY_AFTER_MAX ? event->retry_after_s : (uint32_t)SIGNIN_RETRY_AFTER_MAX;
    result.http_status = event->status <= SIGNIN_STATUS_MAX ? event->status : 0u;
    result.outcome = signin_fetch_driver_outcome(event->outcome);
    result.exchanged = event->exchanged != 0u ? 1u : 0u;
    return result;
}

static bool answer_awaited(const signin_pace *pace, const outcall_answered *event) {
    return pace->in_flight != 0u && pace->go_seq != 0u && event->go_seq == pace->go_seq;
}

static void give_keys(const signin_pace *pace, const unsigned char *scratch, ev_out *out) {
    const keyset_store_t *store = keyset_store((const keyset_session_t *)(const void *)scratch);
    uint32_t count = store->n_keys <= SIGNIN_KEY_COUNT_MAX ? store->n_keys : 0u;
    uint32_t issuer_bytes = signin_pace_issuer_shown(pace);
    signin_keys_fetched fixed;
    unsigned char *place;
    memset(&fixed, 0, sizeof fixed);
    fixed.issuer_bytes = (uint16_t)issuer_bytes;
    fixed.keys_bytes = count * KEYSET_KEY_RECORD_BYTES;
    place = signin_fetch_emit_keys_fetched(out, &fixed, issuer_bytes + fixed.keys_bytes);
    if (place == NULL) return;
    if (issuer_bytes > 0u) memcpy(place, pace->issuer, issuer_bytes);
    if (fixed.keys_bytes > 0u) memcpy(place + issuer_bytes, store->key, fixed.keys_bytes);
    ev_commit(out);
}

void signin_fetch_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const signin_pace *pace = signin_fetch_read_pace(view);
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(out, &bytes);
    outcall_result result;
    (void)head;
    if (pace == NULL || scratch == NULL || bytes < sizeof(signin_fetch_scratch)) return;
    if (!answer_awaited(pace, event)) return;
    result = result_of(event);
    if (event->outcome == SIGNIN_FETCH_DRIVER_ANSWERED) {
        result.outcome = signin_fetch_read_answer(scratch, body_of(view, event), event->status, result.done_arg);
    }
    if (!signin_fetch_emit_result(out, &result)) return;
    if (result.outcome == OUTCALL_OUTCOME_OK) give_keys(pace, scratch, out);
}

void signin_fetch_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const signin_pace *pace = signin_fetch_read_pace(view);
    signin_fetch_status ended;
    (void)head;
    if (pace == NULL || event->service != SIGNIN_FETCH_SERVICE || !signin_pace_awaits(pace, event->call)) return;
    ended = signin_fetch_ended_of(pace, event);
    (void)signin_fetch_emit_fetch_status(out, &ended);
}
