#include <string.h>

#include "tools/parity/old/src/old_internal.h"

static const char keys_path[] = "/cdn-cgi/access/certs";
static const char keys_service[] = "signin";
static const char keys_operation[] = "keys";
static const char no_body[] = "-";

static bool is_key_fetch(const club_request_t *request) {
    core_str_t host = old_issuer_host();
    return host.len > 0 && core_str_eq(request->host, host) &&
           core_str_eq(request->path, (core_str_t){keys_path, sizeof keys_path - 1u});
}

static bool answers_key_fetch(const parity_old_runner *runner, uint32_t slot) {
    const case_step *step = &runner->file->step[runner->queue[slot]];
    core_str_t service = case_text(runner->file, step->answer.service);
    core_str_t operation = case_text(runner->file, step->answer.operation);
    return core_str_eq(service, core_str_from_cstr(keys_service)) &&
           core_str_eq(operation, core_str_from_cstr(keys_operation));
}

static bool take_answer(parity_old_runner *runner, bool key_fetch, uint32_t *step_index) {
    for (uint32_t slot = 0; key_fetch && slot < runner->queued; slot++) {
        if (answers_key_fetch(runner, slot)) {
            *step_index = runner->queue[slot];
            memmove(&runner->queue[slot], &runner->queue[slot + 1u], (runner->queued - slot - 1u) * sizeof runner->queue[0]);
            runner->queued--;
            return true;
        }
    }
    return false;
}

static app_https_rc_t give(core_buf_t *into, uint16_t status, size_t length, app_https_answer_t *answer) {
    if (core_buf_overflow(into)) {
        return APP_HTTPS_TOO_LARGE;
    }
    answer->status = status;
    answer->body_len = length;
    answer->retry_after_s = 0;
    return APP_HTTPS_OK;
}

static app_https_rc_t give_scripted(parity_old_runner *runner, uint32_t step_index, core_buf_t *into,
                                    app_https_answer_t *answer) {
    const case_step *step = &runner->file->step[step_index];
    core_str_t path = case_text(runner->file, step->answer.body);
    runner->counts.scripted++;
    if (!core_str_eq(path, core_str_from_cstr(no_body)) &&
        (runner->bodies.read == NULL || !runner->bodies.read(runner->bodies.context, path, into))) {
        runner->failure = PARITY_OLD_E_BODY;
        return APP_HTTPS_UNREACHABLE;
    }
    return give(into, (uint16_t)step->answer.status, core_buf_len(into), answer);
}

static app_https_rc_t give_keys(parity_old_runner *runner, bool key_fetch, core_buf_t *into, app_https_answer_t *answer) {
    if (!key_fetch) {
        runner->counts.unanswered++;
        return APP_HTTPS_UNREACHABLE;
    }
    runner->counts.key_fetches++;
    core_buf_put_str(into, old_jwks());
    return give(into, 200, core_buf_len(into), answer);
}

static app_https_rc_t outside_exchange(parity_old_runner *runner, const parity_outside_request *asked,
                                       const parity_outside_route *route, core_buf_t *into, app_https_answer_t *answer) {
    uint32_t step_index = 0;
    app_https_rc_t result = APP_HTTPS_UNREACHABLE;
    uint32_t status = PARITY_OUTSIDE_UNANSWERED;
    runner->counts.outside++;
    if (parity_outside_queue_take(&runner->outside_queue, runner->file, route, &step_index)) {
        result = give_scripted(runner, step_index, into, answer);
        if (result == APP_HTTPS_OK) status = answer->status;
    } else {
        runner->counts.unanswered++;
    }
    parity_outside_log(runner->exchanges, runner->step_number, route, asked, status);
    return result;
}

static app_https_rc_t scripted_exchange(void *context, const club_request_t *request, uint64_t deadline_ms, char *body,
                                        size_t capacity, app_https_answer_t *answer) {
    parity_old_runner *runner = context;
    bool key_fetch = is_key_fetch(request);
    uint32_t step_index = 0;
    core_buf_t into;
    parity_outside_request asked = {request->method, request->host, request->path, request->body};
    parity_outside_route route;
    (void)deadline_ms;
    runner->counts.exchanges++;
    if (!core_buf_init(&into, body, capacity)) {
        return APP_HTTPS_BAD_ANSWER;
    }
    if (!key_fetch && parity_outside_route_of(&asked, runner->outside.services, &route)) {
        return outside_exchange(runner, &asked, &route, &into, answer);
    }
    if (take_answer(runner, key_fetch, &step_index)) {
        return give_scripted(runner, step_index, &into, answer);
    }
    return give_keys(runner, key_fetch, &into, answer);
}

app_https_t old_transport(parity_old_runner *runner) {
    return (app_https_t){runner, scripted_exchange};
}

void old_queue_answer(parity_old_runner *runner, uint32_t step_index) {
    const case_step *step = &runner->file->step[step_index % CASE_STEPS];
    core_str_t service = case_text(runner->file, step->answer.service);
    if (step_index < CASE_STEPS && runner->outside.services != 0 && !core_str_eq(service, core_str_from_cstr(keys_service))) {
        (void)parity_outside_queue_add(&runner->outside_queue, step_index);
        return;
    }
    if (runner->queued < CASE_STEPS && step_index < CASE_STEPS) {
        runner->queue[runner->queued++] = (uint16_t)step_index;
    }
}
