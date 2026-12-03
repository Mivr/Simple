#include <string.h>

#include "lib/drv/https/https.h"
#include "tools/parity/new/src/new_internal.h"

enum { KEYS_STATUS = 200 };

static const char keys_service[] = "signin";
static const char keys_operation[] = "keys";
static const char no_body[] = "-";

static uint32_t keys_rule(parity_new_runner *runner, core_str_t body, uint32_t status, uint32_t times) {
    hostsim_answer answer = {.host = new_issuer_host(), .path = new_keys_path(), .body = body, .status = (uint16_t)status,
                             .outcome = HTTPS_ANSWERED, .exchanged = 1, .times = times};
    return hostsim_rule_add(&runner->sim, &answer);
}

parity_new_rc new_serve_keys(parity_new_runner *runner) {
    runner->sim.rule_count = 0;
    for (uint32_t index = 0; index < runner->answer_count; index++) {
        parity_new_answer *answer = &runner->answers[index];
        answer->rule = keys_rule(runner, (core_str_t){answer->body, answer->len}, answer->status, 1);
        if (answer->rule == 0) {
            return PARITY_NEW_E_FULL;
        }
    }
    runner->keys_rule = keys_rule(runner, hostsim_jwks(), KEYS_STATUS, 0);
    return runner->keys_rule == 0 ? PARITY_NEW_E_FULL : PARITY_NEW_OK;
}

static void forget_answer(parity_new_runner *runner, uint32_t index) {
    uint32_t after = runner->answer_count - index - 1u;
    if (after > 0) {
        memmove(&runner->answers[index], &runner->answers[index + 1u], after * sizeof runner->answers[0]);
    }
    runner->answer_count--;
}

void new_count_answers(parity_new_runner *runner) {
    uint32_t index = 0;
    while (index < runner->answer_count) {
        if (hostsim_rule_used(&runner->sim, runner->answers[index].rule) == 0) {
            index++;
            continue;
        }
        runner->counts.scripted++;
        forget_answer(runner, index);
    }
}

static bool answers_key_fetch(const case_file *file, const case_answer *answer) {
    return core_str_eq(case_text(file, answer->service), core_str_from_cstr(keys_service)) &&
           core_str_eq(case_text(file, answer->operation), core_str_from_cstr(keys_operation));
}

static parity_new_rc read_body(parity_new_runner *runner, core_str_t path, parity_new_answer *answer) {
    core_buf_t into;
    answer->len = 0;
    if (core_str_eq(path, core_str_from_cstr(no_body))) {
        return PARITY_NEW_OK;
    }
    if (runner->bodies.read == NULL || !core_buf_init(&into, answer->body, sizeof answer->body) ||
        !runner->bodies.read(runner->bodies.context, path, &into) || core_buf_overflow(&into)) {
        return PARITY_NEW_E_BODY;
    }
    answer->len = (uint32_t)core_buf_len(&into);
    return PARITY_NEW_OK;
}

parity_new_rc new_queue_answer(parity_new_runner *runner, const case_step *step) {
    parity_new_answer *answer;
    parity_new_rc result;
    if (!answers_key_fetch(runner->file, &step->answer)) {
        runner->counts.kept++;
        return PARITY_NEW_OK;
    }
    if (runner->answer_count >= PARITY_NEW_ANSWERS) {
        return PARITY_NEW_E_FULL;
    }
    answer = &runner->answers[runner->answer_count];
    answer->status = step->answer.status;
    result = read_body(runner, case_text(runner->file, step->answer.body), answer);
    if (result != PARITY_NEW_OK) {
        return result;
    }
    runner->answer_count++;
    return new_serve_keys(runner);
}
