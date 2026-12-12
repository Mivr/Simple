#include "tools/parity/new/src/new_internal.h"

static parity_new_rc add_action(parity_new_runner *runner, core_str_t action, new_ask *ask) {
    core_buf_t arguments;
    if (!core_buf_init(&arguments, runner->arguments, sizeof runner->arguments) ||
        !new_with_action(action, ask->arguments, &arguments)) {
        return PARITY_NEW_E_FULL;
    }
    ask->arguments = core_buf_str(&arguments);
    return PARITY_NEW_OK;
}

static parity_new_rc call_arguments(parity_new_runner *runner, const case_call *call, new_ask *ask) {
    core_buf_t substituted;
    core_str_t action = case_text(runner->file, call->action);
    bool resolved = call->form == CASE_FORM_ACTION;
    if (!core_buf_init(&substituted, runner->substituted, sizeof runner->substituted) ||
        !case_substitute(runner->file, &runner->values, call->arguments, &substituted)) {
        return PARITY_NEW_E_FULL;
    }
    ask->name = case_text(runner->file, resolved ? call->family : call->tool);
    ask->arguments = core_buf_str(&substituted);
    if (!resolved) {
        resolved = new_resolve_tool(ask->name, &ask->name, &action);
    }
    return resolved ? add_action(runner, action, ask) : PARITY_NEW_OK;
}

static parity_new_rc ask_step(parity_new_runner *runner, const case_step *step, bool *is_error) {
    new_ask ask = {NEW_ASK_CALL, step->call.credential, case_text(runner->file, step->call.who), {NULL, 0}, {NULL, 0}};
    parity_new_rc result = PARITY_NEW_OK;
    if (step->kind == CASE_CALL) {
        result = call_arguments(runner, &step->call, &ask);
    } else {
        ask.kind = step->kind == CASE_TOOLS_LIST ? NEW_ASK_TOOLS_LIST : NEW_ASK_INITIALIZE;
    }
    return result == PARITY_NEW_OK ? new_ask_server(runner, &ask, is_error) : result;
}

static void queue_following(parity_new_runner *runner, uint32_t index) {
    const case_file *file = runner->file;
    uint32_t next = index + 1u > runner->queued_until ? index + 1u : runner->queued_until;
    while (next < file->step_count && file->step[next].kind == CASE_ANSWER &&
           file->step[next].time == file->step[index].time && new_outside_answer(runner, &file->step[next], next)) {
        next++;
        runner->queued_until = next;
    }
}

static parity_new_rc answer_step(parity_new_runner *runner, const case_step *step, uint32_t index) {
    if (index < runner->queued_until) {
        return PARITY_NEW_OK;
    }
    return new_outside_answer(runner, step, index) ? runner->failure : new_queue_answer(runner, step);
}

static parity_new_rc quiet_step(parity_new_runner *runner, uint32_t index) {
    const case_step *step = &runner->file->step[index];
    parity_new_rc result;
    if (step->kind == CASE_TICKS) {
        return new_ticks(runner, step->ticks);
    }
    if (step->kind == CASE_CRASH) {
        return new_restart(runner);
    }
    result = answer_step(runner, step, index);
    return result == PARITY_NEW_OK ? new_settle(runner) : result;
}

static void capture_step(parity_new_runner *runner, uint32_t index, core_buf_t *transcript) {
    uint32_t slot = runner->file->step[index].capture.slot;
    bool found = case_capture_take(runner->file, index, core_buf_str(&runner->text), &runner->values);
    core_str_t value = {runner->values.value[slot % CASE_CAPTURES], runner->values.len[slot % CASE_CAPTURES]};
    case_put_line(transcript, index + 1u, !found, found ? value : (core_str_t){NULL, 0});
}

static bool asks_the_server(const case_step *step) {
    return step->kind == CASE_CALL || step->kind == CASE_TOOLS_LIST || step->kind == CASE_INITIALIZE;
}

static uint32_t crash_follows(const case_file *file, uint32_t index) {
    uint32_t next = index + 1u;
    bool follows = next < file->step_count && file->step[next].kind == CASE_CRASH;
    return follows && file->step[next].time == file->step[index].time ? 1u : 0u;
}

static parity_new_rc ask_and_put(parity_new_runner *runner, uint32_t index, core_buf_t *transcript) {
    bool is_error = false;
    parity_new_rc result;
    runner->crash_follows = crash_follows(runner->file, index);
    result = ask_step(runner, &runner->file->step[index], &is_error);
    runner->crash_follows = 0;
    if (result == PARITY_NEW_OK) {
        case_put_line(transcript, index + 1u, is_error, core_buf_str(&runner->text));
    }
    return result;
}

static parity_new_rc run_step(parity_new_runner *runner, uint32_t index, core_buf_t *transcript) {
    const case_step *step = &runner->file->step[index];
    parity_new_rc result;
    new_move_clock(runner, step->time);
    runner->step_number = index + 1u;
    if (step->kind == CASE_CAPTURE) {
        capture_step(runner, index, transcript);
        return PARITY_NEW_OK;
    }
    if (asks_the_server(step)) {
        queue_following(runner, index);
        return ask_and_put(runner, index, transcript);
    }
    result = quiet_step(runner, index);
    case_put_line(transcript, index + 1u, false, (core_str_t){NULL, 0});
    return result;
}

static bool runnable(const parity_new_runner *runner, const case_file *file, const core_buf_t *transcript) {
    return runner != NULL && runner->files.ops != NULL && file != NULL && transcript != NULL && file->step_count > 0 &&
           file->step_count <= CASE_STEPS;
}

static void begin_run(parity_new_runner *runner, const case_file *file) {
    runner->file = file;
    runner->step_number = 0;
    runner->queued_until = 0;
    runner->settle_count = 0;
    runner->failure = PARITY_NEW_OK;
    parity_outside_queue_clear(&runner->outside_queue);
    case_values_clear(&runner->values);
}

parity_new_rc parity_new_run(parity_new_runner *runner, const case_file *file, core_buf_t *transcript) {
    parity_new_rc result;
    if (!runnable(runner, file, transcript) || !core_buf_init(&runner->text, runner->text_room, sizeof runner->text_room)) {
        return PARITY_NEW_E_ARG;
    }
    begin_run(runner, file);
    result = new_start(runner, file->step[0].time);
    case_put_head(transcript, case_text(file, file->case_id));
    for (uint32_t index = 0; index < file->step_count && result == PARITY_NEW_OK; index++) {
        result = run_step(runner, index, transcript);
        if (result == PARITY_NEW_OK) result = runner->failure;
    }
    if (result == PARITY_NEW_OK && core_buf_overflow(transcript)) {
        return PARITY_NEW_E_FULL;
    }
    return result == PARITY_NEW_OK ? new_stop(runner) : result;
}

const char *parity_new_rc_text(parity_new_rc result) {
    static const char *const texts[] = {"ok",
                                        "a null or empty argument",
                                        "the new host did not start",
                                        "a token name the key fixture does not hold",
                                        "a scripted answer's body could not be read",
                                        "the new host stopped during a step",
                                        "the new host did not come to rest, or Front's declarations were not complete 30 ticks after a start",
                                        "a request, a reply or the transcript did not fit",
                                        "the seed log could not be converted"};
    size_t index = (size_t)result;
    return index < sizeof texts / sizeof texts[0] ? texts[index] : "unknown result";
}
