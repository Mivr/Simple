#include <string.h>

#include "systems/venue/people/people/tests/people_model.h"

typedef struct verdict {
    uint32_t person;
    uint32_t holder;
    uint8_t request;
    uint8_t reason;
    uint8_t outcome;
} verdict;

static bool call_ok(const call_request *call) {
    return call->ticket.tool <= CALL_TOOL_MAX && call->ticket.reserved == 0 && call->ticket.caller >= 1 &&
           call->ticket.caller <= 3 && call->args_bytes <= CALL_ARGS_MAX && call->address.system >= 1 &&
           call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1 && call->address.slot <= CALL_SLOT_MAX;
}

static void answer(model_output *output, const model_case *input, const verdict *result) {
    bool taken = result->reason == PEOPLE_REJECT_EMAIL_TAKEN;
    people_answered answered = {.call = input->call, .person = result->person, .holder = result->holder,
                                .text_bytes = taken ? (uint16_t)input->second.bytes : 0u, .outcome = result->outcome,
                                .reason = result->reason, .name_given = input->name_given,
                                .email_given = input->email_given};
    (void)people_model_push(output, PEOPLE_ANSWERED, &answered, sizeof answered);
    if (taken) model_append(output, &input->second);
}

static void refuse(model_output *output, const model_case *input, const verdict *result) {
    people_rejected rejected = {.person = result->person, .holder = result->holder, .request = result->request,
                                .reason = result->reason};
    verdict refused = *result;
    refused.outcome = PEOPLE_OUTCOME_REFUSED;
    (void)people_model_push(output, PEOPLE_REJECTED, &rejected, sizeof rejected);
    answer(output, input, &refused);
}

static uint8_t add_problem(const model_case *input, uint32_t *holder) {
    const model_span *name = &input->first;
    const model_span *email = &input->second;
    *holder = 0;
    if (name->bytes == 0 && email->bytes == 0) return PEOPLE_REJECT_BAD_NAME;
    if (name->bytes > 0 && !model_name_ok(name)) return PEOPLE_REJECT_BAD_NAME;
    if (email->bytes > 0 && !model_email_ok(email)) return PEOPLE_REJECT_BAD_EMAIL;
    if (email->bytes > 0) *holder = model_holder(input->people, email, 0);
    if (*holder != 0) return PEOPLE_REJECT_EMAIL_TAKEN;
    return input->people->n_people >= PEOPLE_CAP ? PEOPLE_REJECT_FULL : 0;
}

static void push_added(model_output *output, uint32_t person, const model_span *name, const model_span *email) {
    model_span shown = *name;
    people_added added = {.person = person, .email_bytes = (uint16_t)email->bytes};
    if (shown.bytes == 0) {
        while (shown.bytes < email->bytes && email->text[shown.bytes] != '@') shown.bytes++;
        memcpy(shown.text, email->text, shown.bytes);
    }
    added.name_bytes = (uint16_t)shown.bytes;
    (void)people_model_push(output, PEOPLE_ADDED, &added, sizeof added);
    model_append(output, &shown);
    model_append(output, email);
}

void people_model_add(const model_case *input, model_output *output) {
    verdict result = {.request = PEOPLE_REQUEST_ADD, .reason = PEOPLE_REJECT_BAD_COMMAND};
    if (!call_ok(&input->call)) return;
    if (input->first.bytes <= PEOPLE_NAME_MAX && input->second.bytes <= PEOPLE_EMAIL_MAX) {
        result.reason = add_problem(input, &result.holder);
    }
    if (result.reason != 0) {
        refuse(output, input, &result);
        return;
    }
    result.person = input->people->n_people + 1u;
    result.outcome = PEOPLE_OUTCOME_CHANGED;
    push_added(output, result.person, &input->first, &input->second);
    answer(output, input, &result);
}

static uint8_t email_problem(const model_case *input, uint32_t *holder) {
    *holder = 0;
    if (input->second.bytes == 0) return 0;
    if (!model_email_ok(&input->second)) return PEOPLE_REJECT_BAD_EMAIL;
    *holder = model_holder(input->people, &input->second, input->person);
    return *holder != 0 ? PEOPLE_REJECT_EMAIL_TAKEN : 0;
}

static bool email_step(const model_case *input, model_output *output, verdict *result) {
    model_span stored = model_email_of(input->people, input->person);
    people_email_set set = {.person = input->person, .email_bytes = (uint16_t)input->second.bytes};
    result->reason = email_problem(input, &result->holder);
    if (result->reason != 0 || model_same(&stored, &input->second)) return false;
    (void)people_model_push(output, PEOPLE_EMAIL_SET, &set, sizeof set);
    model_append(output, &input->second);
    return true;
}

static bool name_step(const model_case *input, model_output *output, verdict *result) {
    model_span stored = model_name_of(input->people, input->person);
    people_named named = {.person = input->person, .name_bytes = (uint16_t)input->first.bytes};
    if (!model_name_ok(&input->first)) result->reason = PEOPLE_REJECT_BAD_NAME;
    if (result->reason != 0 || model_same(&stored, &input->first)) return false;
    (void)people_model_push(output, PEOPLE_NAMED, &named, sizeof named);
    model_append(output, &input->first);
    return true;
}

static void update_steps(const model_case *input, model_output *output, verdict *result) {
    bool changed = false;
    if (input->email_given) changed = email_step(input, output, result);
    if (input->name_given && result->reason == 0) changed = name_step(input, output, result) || changed;
    result->outcome = changed ? PEOPLE_OUTCOME_CHANGED : PEOPLE_OUTCOME_UNCHANGED;
}

void model_update(const model_case *input, model_output *output) {
    verdict result = {.person = input->person, .request = PEOPLE_REQUEST_UPDATE};
    if (!call_ok(&input->call)) return;
    if (input->first.bytes > PEOPLE_NAME_MAX || input->second.bytes > PEOPLE_EMAIL_MAX ||
        (!input->name_given && !input->email_given)) {
        result.person = 0;
        result.reason = PEOPLE_REJECT_BAD_COMMAND;
    } else if (!model_exists(input->people, input->person)) {
        result.reason = PEOPLE_REJECT_NO_PERSON;
    } else if (!model_active(input->people, input->person)) {
        result.reason = PEOPLE_REJECT_REMOVED;
    } else {
        update_steps(input, output, &result);
    }
    if (result.reason != 0) refuse(output, input, &result);
    else answer(output, input, &result);
}

void model_remove(const model_case *input, model_output *output) {
    verdict result = {.person = input->person, .request = PEOPLE_REQUEST_REMOVE};
    people_removed removed = {.person = input->person};
    if (!call_ok(&input->call)) return;
    if (!model_exists(input->people, input->person)) {
        result.reason = PEOPLE_REJECT_NO_PERSON;
        refuse(output, input, &result);
        return;
    }
    result.outcome = PEOPLE_OUTCOME_UNCHANGED;
    if (model_active(input->people, input->person)) {
        (void)people_model_push(output, PEOPLE_REMOVED, &removed, sizeof removed);
        result.outcome = PEOPLE_OUTCOME_CHANGED;
    }
    answer(output, input, &result);
}
