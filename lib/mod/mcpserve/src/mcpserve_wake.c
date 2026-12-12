#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

const clockwake_probe mcpserve_clock_probe = {
    .selector = "mcpserve.calls", .wake_offset = offsetof(mcpserve_calls, wake_s), .need = mcpserve_need_view};

static clockwake_need need_seconds(uint32_t seconds) {
    clockwake_need need = {.seconds = seconds, .data_time = false};
    return need;
}

static uint32_t least_of(uint32_t held, uint32_t seconds) {
    if (seconds == 0u) return held;
    return held == 0u || seconds < held ? seconds : held;
}

static bool marked(uint32_t calls, uint32_t index) {
    return (calls >> index & 1u) != 0u;
}

static bool email_known(const mcpserve_call *call, const mcpserve_directory *emails, core_str_t also) {
    core_str_t email = {NULL, 0};
    if (call->pending.state != MCPSERVE_PARKED || !mcpserve_parked_email(call, &email)) return false;
    if (also.len > 0u && caller_email_equal(email, also)) return true;
    return mcpserve_person_of(emails, email) != 0u;
}

static uint32_t call_need(const mcpserve_call *call, uint32_t left_s, uint8_t fresh, bool known) {
    if (call->refused != 0u || fresh != 0u) return 1;
    if (known && left_s > 0u) return 1;
    return left_s;
}

clockwake_need mcpserve_need(const mcpserve_calls *calls, const mcpserve_directory *emails) {
    const core_str_t none = {NULL, 0};
    uint32_t least = 0;
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        const mcpserve_call *call = &calls->calls[index];
        if (call->used != 1u) continue;
        least = least_of(least, call_need(call, call->left_s, call->fresh, email_known(call, emails, none)));
    }
    return need_seconds(least);
}

clockwake_need mcpserve_need_view(const ev_view *view, int64_t time_us) {
    const mcpserve_calls *calls = mcpserve_read_calls(view);
    (void)time_us;
    if (calls == NULL) return need_seconds(0);
    return mcpserve_need(calls, mcpserve_read_emails(view));
}

void mcpserve_post_opened(const mcpserve_work *work) {
    if (work->opened == 0u || work->calls == NULL) return;
    (void)clockwake_after_step(work->out, MCPSERVE_SLOT_WAKE, need_seconds(1), work->calls->wake_s);
}

void mcpserve_post_known(const mcpserve_work *work, core_str_t email) {
    const mcpserve_calls *calls = mcpserve_read_calls(work->view);
    const mcpserve_directory *emails = mcpserve_read_emails(work->view);
    if (calls == NULL) return;
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        const mcpserve_call *call = &calls->calls[index];
        if (marked(work->moved_calls, index) || !mcpserve_call_waits(call) || !email_known(call, emails, email)) continue;
        (void)clockwake_after_step(work->out, MCPSERVE_SLOT_WAKE, need_seconds(1), calls->wake_s);
        return;
    }
}

static uint32_t ticked(const mcpserve_work *work, uint32_t index, const mcpserve_call *call, const clock_tick *tick) {
    const core_str_t none = {NULL, 0};
    uint32_t left_s = call->fresh != 0u ? call->left_s : mcpserve_left_after(call->left_s, tick->missed);
    if (!marked(work->moved_calls, index)) {
        return call_need(call, left_s, 0, email_known(call, mcpserve_read_emails(work->view), none));
    }
    return marked(work->sent_calls, index) ? call_need(call, left_s, 0, false) : 0u;
}

void mcpserve_post_tick(const mcpserve_work *work, const clock_tick *tick) {
    const mcpserve_calls *calls = mcpserve_read_calls(work->view);
    uint32_t least = 0;
    if (calls == NULL) return;
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        if (calls->calls[index].used != 1u) continue;
        least = least_of(least, ticked(work, index, &calls->calls[index], tick));
    }
    (void)clockwake_after_tick(work->out, MCPSERVE_SLOT_WAKE, need_seconds(least), tick);
}

static bool marks(const mcpserve_call *call, uint64_t origin_seq) {
    if (call->used != 1u) return false;
    if (call->envelope_seq == origin_seq) return true;
    return call->ask_seq == origin_seq && call->pending.state == MCPSERVE_PARKED;
}

void mcpserve_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const mcpserve_calls *calls = mcpserve_read_calls(view);
    if (calls == NULL || head->cause != 0u || event->origin_seq == 0u) return;
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        if (!marks(&calls->calls[index], event->origin_seq)) continue;
        (void)clockwake_after_step(out, MCPSERVE_SLOT_WAKE, need_seconds(1), calls->wake_s);
        return;
    }
}
