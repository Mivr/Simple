#include <string.h>

#include "systems/venue/people/people/tests/people_model.h"

static void push_known(model_output *output, uint64_t conn, uint32_t person, const model_span *email) {
    caller_known known = {.conn = conn, .person = person, .email_bytes = (uint16_t)email->bytes};
    (void)people_model_push(output, PEOPLE_CALLER_KNOWN, &known, sizeof known);
    model_append(output, email);
}

static void push_refused(model_output *output, uint64_t conn, const model_span *email, uint8_t reason) {
    caller_refused refused = {.conn = conn, .email_bytes = (uint16_t)email->bytes, .reason = reason};
    (void)people_model_push(output, PEOPLE_CALLER_REFUSED, &refused, sizeof refused);
    model_append(output, email);
}

static bool local_part_is(const model_span *name, const model_span *email) {
    uint32_t local = 0;
    while (local < email->bytes && email->text[local] != '@') local++;
    return name->bytes == local && memcmp(name->text, email->text, local) == 0;
}

static bool add_fits(const model_span *name, const model_span *email) {
    uint32_t stored = local_part_is(name, email) ? 0u : name->bytes;
    return name->bytes <= PEOPLE_NAME_MAX && stored + email->bytes <= PEOPLE_ADD_TEXT_MAX;
}

static uint8_t add_problem(const model_case *input, uint32_t *holder) {
    const model_span *name = &input->second;
    const model_span *email = &input->first;
    *holder = 0;
    if (name->bytes > 0 && !model_name_ok(name)) return PEOPLE_REJECT_BAD_NAME;
    *holder = model_holder(input->people, email, 0);
    if (*holder != 0) return PEOPLE_REJECT_EMAIL_TAKEN;
    return input->people->n_people >= PEOPLE_CAP ? PEOPLE_REJECT_FULL : 0;
}

static void add_caller(const model_case *input, uint64_t conn, model_output *output) {
    uint32_t holder = 0;
    uint8_t reason = add_problem(input, &holder);
    uint32_t person = input->people->n_people + 1u;
    people_rejected rejected = {.holder = holder, .request = PEOPLE_REQUEST_CALLER, .reason = reason};
    people_added added = {.person = person, .email_bytes = (uint16_t)input->first.bytes};
    model_span shown = input->second;
    if (reason != 0) {
        (void)people_model_push(output, PEOPLE_REJECTED, &rejected, sizeof rejected);
        push_refused(output, conn, &input->first, CALLER_NOT_ADDED);
        return;
    }
    if (shown.bytes == 0) {
        while (shown.bytes < input->first.bytes && input->first.text[shown.bytes] != '@') shown.bytes++;
        memcpy(shown.text, input->first.text, shown.bytes);
    }
    added.name_bytes = (uint16_t)shown.bytes;
    (void)people_model_push(output, PEOPLE_ADDED, &added, sizeof added);
    model_append(output, &shown);
    model_append(output, &input->first);
    push_known(output, conn, person, &input->first);
}

void model_ask(const model_case *input, uint64_t conn, model_output *output) {
    const model_span *email = &input->first;
    uint32_t holder;
    if (email->bytes > CALLER_EMAIL_MAX || input->second.bytes > CALLER_NAME_MAX) return;
    holder = model_holder(input->people, email, 0);
    if (holder != 0) {
        model_span held = model_email_of(input->people, holder);
        push_known(output, conn, holder, &held);
    } else if (!model_email_ok(email)) {
        push_refused(output, conn, email, CALLER_BAD_EMAIL);
    } else if (input->people->n_people >= PEOPLE_CAP) {
        push_refused(output, conn, email, CALLER_FULL);
    } else if (!add_fits(&input->second, email)) {
        push_refused(output, conn, email, CALLER_BAD_EMAIL);
    } else {
        add_caller(input, conn, output);
    }
}

static bool wins(const model_case *input, const model_span *email) {
    uint32_t other = model_holder(input->people, email, input->person);
    return model_email_ok(email) && (other == 0u || other > input->person);
}

void model_added(const model_case *input, model_output *output) {
    uint32_t count = input->people->n_people;
    bool placeable = input->person >= 1u && input->person <= PEOPLE_CAP && input->person - 1u <= count;
    if (input->first.bytes > PEOPLE_NAME_MAX || input->second.bytes > PEOPLE_EMAIL_MAX || !placeable) return;
    if (input->person != 0u && wins(input, &input->second)) push_known(output, 0, input->person, &input->second);
}

void model_email_set(const model_case *input, model_output *output) {
    caller_gone gone = {.person = input->person};
    if (!model_exists(input->people, input->person) || input->second.bytes > PEOPLE_EMAIL_MAX) return;
    if (model_active(input->people, input->person) && wins(input, &input->second)) {
        push_known(output, 0, input->person, &input->second);
        return;
    }
    (void)people_model_push(output, PEOPLE_CALLER_GONE, &gone, sizeof gone);
}

void model_resend(const model_case *input, uint32_t from, model_output *output) {
    uint32_t limit = input->people->n_people < PEOPLE_CAP ? input->people->n_people : PEOPLE_CAP;
    uint32_t begin = from < limit ? from : limit;
    uint32_t end = begin + PEOPLE_BATCH < limit ? begin + PEOPLE_BATCH : limit;
    people_seed_next next = {.next = end, .done = end >= limit};
    for (uint32_t index = begin; index < end; index++) {
        model_span email = model_email_of(input->people, index + 1u);
        if (model_email_ok(&email) && model_holder(input->people, &email, 0) == index + 1u) {
            push_known(output, 0, index + 1u, &email);
        }
    }
    (void)people_model_push(output, PEOPLE_SEED_NEXT, &next, sizeof next);
}
