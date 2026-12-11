#include "tools/parity/old/src/old_internal.h"

static parity_old_rc add_action(parity_old_runner *runner, core_str_t action, old_ask *ask) {
    core_buf_t arguments;
    if (!core_buf_init(&arguments, runner->arguments, sizeof runner->arguments) ||
        !old_with_action(action, ask->arguments, &arguments)) {
        return PARITY_OLD_E_FULL;
    }
    ask->arguments = core_buf_str(&arguments);
    return PARITY_OLD_OK;
}

static parity_old_rc call_arguments(parity_old_runner *runner, const case_call *call, old_ask *ask) {
    core_buf_t substituted;
    core_str_t action = case_text(runner->file, call->action);
    bool resolved = call->form == CASE_FORM_ACTION;
    if (!core_buf_init(&substituted, runner->substituted, sizeof runner->substituted) ||
        !case_substitute(runner->file, &runner->values, call->arguments, &substituted)) {
        return PARITY_OLD_E_FULL;
    }
    ask->name = case_text(runner->file, resolved ? call->family : call->tool);
    ask->arguments = core_buf_str(&substituted);
    if (!resolved) {
        resolved = old_resolve_tool(&runner->app, ask->name, &ask->name, &action);
    }
    return resolved ? add_action(runner, action, ask) : PARITY_OLD_OK;
}

static parity_old_rc ask_step(parity_old_runner *runner, const case_step *step, bool *is_error) {
    old_ask ask = {OLD_ASK_CALL, step->call.credential, case_text(runner->file, step->call.who), {NULL, 0}, {NULL, 0}};
    parity_old_rc result = PARITY_OLD_OK;
    if (step->kind == CASE_CALL) {
        result = call_arguments(runner, &step->call, &ask);
    } else {
        ask.kind = step->kind == CASE_TOOLS_LIST ? OLD_ASK_TOOLS_LIST : OLD_ASK_INITIALIZE;
    }
    return result == PARITY_OLD_OK ? old_ask_server(runner, &ask, is_error) : result;
}

static parity_old_rc ticks_step(parity_old_runner *runner, uint32_t ticks) {
    parity_old_rc result = PARITY_OLD_OK;
    for (uint32_t tick = 0; tick < ticks && result == PARITY_OLD_OK; tick++) {
        result = old_tick(runner, true);
    }
    return result;
}

static parity_old_rc quiet_step(parity_old_runner *runner, uint32_t index) {
    const case_step *step = &runner->file->step[index];
    if (step->kind == CASE_TICKS) {
        return ticks_step(runner, step->ticks);
    }
    if (step->kind == CASE_CRASH) {
        return old_restart(runner);
    }
    old_queue_answer(runner, index);
    return PARITY_OLD_OK;
}

static void capture_step(parity_old_runner *runner, uint32_t index, core_buf_t *transcript) {
    uint32_t slot = runner->file->step[index].capture.slot;
    bool found = case_capture_take(runner->file, index, core_buf_str(&runner->text), &runner->values);
    core_str_t value = {runner->values.value[slot % CASE_CAPTURES], runner->values.len[slot % CASE_CAPTURES]};
    case_put_line(transcript, index + 1u, !found, found ? value : (core_str_t){NULL, 0});
}

static parity_old_rc ask_and_put(parity_old_runner *runner, uint32_t index, core_buf_t *transcript) {
    bool is_error = false;
    parity_old_rc result = ask_step(runner, &runner->file->step[index], &is_error);
    if (result == PARITY_OLD_OK) {
        case_put_line(transcript, index + 1u, is_error, core_buf_str(&runner->text));
    }
    return result;
}

static parity_old_rc run_step(parity_old_runner *runner, uint32_t index, core_buf_t *transcript) {
    const case_step *step = &runner->file->step[index];
    parity_old_rc result;
    old_move_clock(runner, step->time);
    runner->step_number = index + 1u;
    if (step->kind == CASE_CAPTURE) {
        capture_step(runner, index, transcript);
        return PARITY_OLD_OK;
    }
    if (step->kind == CASE_CALL || step->kind == CASE_TOOLS_LIST || step->kind == CASE_INITIALIZE) {
        return ask_and_put(runner, index, transcript);
    }
    result = quiet_step(runner, index);
    case_put_line(transcript, index + 1u, false, (core_str_t){NULL, 0});
    return result;
}

static bool runnable(const parity_old_runner *runner, const case_file *file, const core_buf_t *transcript) {
    return runner != NULL && file != NULL && transcript != NULL && file->step_count > 0 && file->step_count <= CASE_STEPS;
}

parity_old_rc parity_old_run(parity_old_runner *runner, const case_file *file, core_buf_t *transcript) {
    parity_old_rc result;
    if (!runnable(runner, file, transcript) || !core_buf_init(&runner->text, runner->text_room, sizeof runner->text_room)) {
        return PARITY_OLD_E_ARG;
    }
    runner->file = file;
    runner->queued = 0;
    runner->step_number = 0;
    parity_outside_queue_clear(&runner->outside_queue);
    case_values_clear(&runner->values);
    result = old_start(runner, file->step[0].time);
    case_put_head(transcript, case_text(file, file->case_id));
    for (uint32_t index = 0; index < file->step_count && result == PARITY_OLD_OK; index++) {
        result = run_step(runner, index, transcript);
    }
    if (result == PARITY_OLD_OK && core_buf_overflow(transcript)) {
        return PARITY_OLD_E_FULL;
    }
    return result;
}

const char *parity_old_rc_text(parity_old_rc result) {
    static const char *const texts[] = {"ok",
                                        "a null or empty argument",
                                        "the old app did not open",
                                        "a token name the key fixture does not hold",
                                        "a scripted answer's body could not be read",
                                        "the old app could not append to its log",
                                        "the old app's outside calls did not settle",
                                        "a request, a reply or the transcript did not fit",
                                        "a file could not be written",
                                        "the seed was refused by the old app"};
    size_t index = (size_t)result;
    return index < sizeof texts / sizeof texts[0] ? texts[index] : "unknown result";
}
