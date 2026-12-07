#include "systems/money/money/forecast/tests/forecast_model.h"

#include <string.h>

enum { MODEL_MICROS = 1000000, MODEL_CAP = 1024 };

static const uint32_t model_none = UINT32_MAX;

static uint32_t model_count(const forecast_nights *state) {
    return state->n_nights < MODEL_CAP ? state->n_nights : MODEL_CAP;
}

static uint32_t model_index(const forecast_nights *state, int32_t night) {
    for (uint32_t index = 0; index < model_count(state); index++) {
        if (state->record[index].night == night) return index;
    }
    return model_none;
}

static int64_t model_seconds(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / MODEL_MICROS;
}

bool forecast_model_call_holds(const call_request *call) {
    bool ticket = call->ticket.tool <= 159u && call->ticket.reserved == 0u && call->ticket.caller >= 1u &&
                  call->ticket.caller <= 3u;
    bool address = call->address.system >= 1u && call->address.system <= 16u && call->address.slot >= 1u &&
                   call->address.slot <= 5u;
    return ticket && address && call->args_bytes <= 65472u;
}

void model_fold_set(forecast_nights *state, const forecast_record *record, int64_t time_us) {
    forecast_record stored = *record;
    uint32_t index = model_index(state, record->night);
    uint32_t place = 0;
    stored.made_utc = model_seconds(time_us);
    if (index != model_none) {
        state->record[index] = stored;
        return;
    }
    if (state->n_nights >= MODEL_CAP) {
        if (state->n_rejected < UINT32_MAX) state->n_rejected++;
        return;
    }
    while (place < state->n_nights && state->record[place].night < record->night) place++;
    for (uint32_t move = state->n_nights; move > place; move--) state->record[move] = state->record[move - 1u];
    state->record[place] = stored;
    state->n_nights++;
}

void model_fold_cleared(forecast_nights *state, int32_t night) {
    uint32_t index = model_index(state, night);
    uint32_t count = model_count(state);
    if (index == model_none) return;
    for (uint32_t move = index; move + 1u < count; move++) state->record[move] = state->record[move + 1u];
    memset(&state->record[count - 1u], 0, sizeof state->record[0]);
    state->n_nights = count - 1u;
}

void model_fold_rejected(forecast_nights *state) {
    if (state->n_rejected < UINT32_MAX) state->n_rejected++;
}

static bool amount_ok(int64_t cents) {
    return cents >= 0 && cents <= 100000000;
}

static bool amounts_ok(const money_forecast_put *put) {
    const int64_t amounts[5] = {put->low_cents, put->expected_cents, put->high_cents, put->bar_cents, put->door_cents};
    const uint8_t bits[5] = {1, 0, 2, 4, 8};
    for (uint32_t index = 0; index < 5u; index++) {
        if (!amount_ok(amounts[index])) return false;
        if (bits[index] != 0u && amounts[index] != 0 && (put->has & bits[index]) == 0u) return false;
    }
    if ((put->has & 1u) != 0u && put->low_cents > put->expected_cents) return false;
    if ((put->has & 2u) != 0u && put->high_cents < put->expected_cents) return false;
    return put->bar_cents + put->door_cents <= put->expected_cents;
}

static uint8_t model_problem(const model_request *request) {
    const money_forecast_put *put = request->put;
    if ((put->has & 0xF0u) != 0u || put->reserved[0] != 0u || put->reserved[1] != 0u || put->reserved[2] != 0u) return 1;
    if (model_seconds(request->time_us) <= 0) return 1;
    if (put->night < 10957 || put->night > 47481) return 2;
    return amounts_ok(put) ? 0 : 3;
}

static void push(model_output *output, uint16_t kind, const void *bytes, uint32_t length) {
    model_record *record = &output->record[output->count++];
    memset(record, 0, sizeof *record);
    record->kind = kind;
    record->length = length;
    memcpy(record->bytes, bytes, length);
}

typedef struct model_answer {
    uint8_t outcome;
    uint8_t reason;
    const forecast_record *replaced;
} model_answer;

static void push_answer(model_output *output, const money_forecast_put *put, const model_answer *answer) {
    money_answered_money answered = {.call = put->call, .night = put->night, .outcome = answer->outcome,
                                     .reason = answer->reason};
    if (answer->replaced != NULL) {
        answered.replaced = 1;
        answered.replaced_made_utc = answer->replaced->made_utc;
        answered.replaced_expected_cents = answer->replaced->expected_cents;
        answered.replaced_source = answer->replaced->source;
    }
    push(output, MONEY_ANSWERED_MONEY, &answered, sizeof answered);
}

static forecast_record model_candidate(const model_request *request) {
    const money_forecast_put *put = request->put;
    forecast_record record = {.night = put->night, .has = put->has, .source = 2, .low_cents = put->low_cents,
                              .expected_cents = put->expected_cents, .high_cents = put->high_cents,
                              .bar_cents = put->bar_cents, .door_cents = put->door_cents};
    record.made_utc = model_seconds(request->time_us);
    return record;
}

static bool same_but_time(const forecast_record *stored, const forecast_record *candidate) {
    forecast_record copy = *candidate;
    copy.made_utc = stored->made_utc;
    return memcmp(stored, &copy, sizeof copy) == 0;
}

static uint8_t stored_problem(const forecast_nights *state, const forecast_record *stored, int64_t made_utc) {
    if (stored != NULL && stored->made_utc > made_utc) return 4;
    if (stored == NULL && state->n_nights >= MODEL_CAP) return 5;
    return 0;
}

static void model_refuse(model_output *output, const money_forecast_put *put, uint8_t reason) {
    money_forecast_rejected rejected = {.night = put->night, .command = 1, .reason = reason};
    model_answer answer = {.outcome = MONEY_OUTCOME_REFUSED, .reason = reason};
    push(output, MONEY_FORECAST_REJECTED, &rejected, sizeof rejected);
    push_answer(output, put, &answer);
}

static void model_decide(const forecast_nights *state, const model_request *request, model_output *output) {
    forecast_record candidate = model_candidate(request);
    uint32_t index = model_index(state, request->put->night);
    const forecast_record *stored = index == model_none ? NULL : &state->record[index];
    uint8_t reason = stored_problem(state, stored, candidate.made_utc);
    model_answer answer = {.outcome = MONEY_OUTCOME_CHANGED, .replaced = stored};
    money_forecast_set set;
    if (reason != 0u) {
        model_refuse(output, request->put, reason);
        return;
    }
    answer.outcome = stored != NULL && same_but_time(stored, &candidate) ? MONEY_OUTCOME_UNCHANGED : MONEY_OUTCOME_CHANGED;
    if (answer.outcome == MONEY_OUTCOME_UNCHANGED) answer.replaced = NULL;
    memcpy(&set, &candidate, sizeof set);
    if (answer.outcome == MONEY_OUTCOME_CHANGED) push(output, MONEY_FORECAST_SET, &set, sizeof set);
    push_answer(output, request->put, &answer);
}

void forecast_model_put(const forecast_nights *state, const model_request *request, model_output *output) {
    uint8_t problem;
    output->count = 0;
    if (!forecast_model_call_holds(&request->put->call)) return;
    problem = model_problem(request);
    if (problem != 0u) {
        model_refuse(output, request->put, problem);
        return;
    }
    model_decide(state, request, output);
}

void model_fold_output(forecast_nights *state, const model_output *output, int64_t time_us) {
    for (uint32_t index = 0; index < output->count; index++) {
        const model_record *record = &output->record[index];
        forecast_record stored;
        if (record->kind == MONEY_FORECAST_SET) {
            memset(&stored, 0, sizeof stored);
            memcpy(&stored, record->bytes, sizeof(money_forecast_set));
            model_fold_set(state, &stored, time_us);
        }
        if (record->kind == MONEY_FORECAST_REJECTED) model_fold_rejected(state);
    }
}
