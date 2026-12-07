#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_model.h"

#include <stdio.h>
#include <string.h>

enum { MODEL_EVENT_QUIET = 0x63, MODEL_EVENT_WINTER = 0x5f, MODEL_EVENT_AFTER = 0x60, MODEL_NIGHT_BUSY = 20792 };

enum { MODEL_NIGHT_QUIET = 20799 };

typedef struct model_verdict {
    const char *text;
    uint8_t late;
} model_verdict;

static size_t model_put(char *json, size_t used, size_t capacity, const char *text) {
    size_t length = strlen(text);
    if (used + length + 1u > capacity) return used;
    memcpy(json + used, text, length + 1u);
    return used + length;
}

static size_t model_put_value(char *json, size_t used, size_t capacity, const model_pick *pick) {
    if (pick->json != NULL) return model_put(json, used, capacity, pick->json);
    if (used + pick->repeat + 3u > capacity) return used;
    json[used++] = '"';
    memset(json + used, 'a', pick->repeat);
    used += pick->repeat;
    json[used++] = '"';
    json[used] = '\0';
    return used;
}

bool reserve_ask_model_given(const model_pick *pick) {
    return pick->json != NULL || pick->repeat > 0u;
}

typedef struct model_out {
    char *json;
    size_t capacity;
} model_out;

static size_t model_put_member(const model_out *out, size_t used, const model_call *call, size_t index) {
    const model_pick *pick = call->chosen[index];
    char *json = out->json;
    size_t capacity = out->capacity;
    if (!reserve_ask_model_given(pick)) return used;
    if (used > 1u) used = model_put(json, used, capacity, ",");
    used = model_put(json, used, capacity, "\"");
    used = model_put(json, used, capacity, call->members[index].name);
    used = model_put(json, used, capacity, "\":");
    return model_put_value(json, used, capacity, pick);
}

uint32_t reserve_ask_model_json(const model_call *call, char *json, size_t capacity) {
    model_out out = {json, capacity};
    size_t used = model_put(json, 0, capacity, "{");
    if (call->unknown_at == 1u) used = model_put(json, used, capacity, "\"zz\":1");
    for (size_t step = 0; step < call->member_count; step++) {
        size_t index = call->reversed ? call->member_count - 1u - step : step;
        used = model_put_member(&out, used, call, index);
    }
    if (call->unknown_at == 2u) used = model_put(json, used, capacity, used > 1u ? ",\"zz\":1" : "\"zz\":1");
    used = model_put(json, used, capacity, "}");
    return (uint32_t)used;
}

static const char *model_target_text(const model_call *call) {
    bool by_event = reserve_ask_model_given(call->chosen[0]);
    bool by_night = reserve_ask_model_given(call->chosen[1]);
    if (by_event && by_night) return "give event_id or date, not both";
    if (!by_event && !by_night) return "give event_id or date";
    if (call->tool != RESERVATIONS_TOOL_BOOK) return NULL;
    return by_event ? call->chosen[0]->lookup : call->chosen[1]->lookup;
}

static const char *model_cross_text(const model_call *call, size_t index) {
    bool target_tool = call->tool == RESERVATIONS_TOOL_LIST || call->tool == RESERVATIONS_TOOL_BOOK;
    if (target_tool && index == 1u) return model_target_text(call);
    if (call->tool != RESERVATIONS_TOOL_UPDATE || index != 4u) return NULL;
    for (size_t member = 1; member <= 4u; member++) {
        if (reserve_ask_model_given(call->chosen[member])) return NULL;
    }
    return "give at least one of table, party_size, arrival, notes";
}

static model_verdict model_judge(const model_call *call) {
    model_verdict verdict = {.text = NULL, .late = 0};
    if (call->unknown_at != 0u) {
        verdict.text = "unknown argument zz";
        return verdict;
    }
    for (size_t index = 0; index < call->member_count && verdict.text == NULL; index++) {
        verdict.text = call->chosen[index]->text;
        if (verdict.text == NULL) verdict.text = model_cross_text(call, index);
    }
    for (size_t index = 0; index < call->member_count && verdict.text == NULL && verdict.late == 0u; index++) {
        verdict.late = call->chosen[index]->late;
    }
    return verdict;
}

static void model_answer(model_expect *want, const reservations_answered *answered, const char *text) {
    reservations_answered fixed = *answered;
    size_t length = text == NULL ? 0u : strlen(text);
    fixed.text_bytes = (uint16_t)length;
    memset(want->payload, 0, sizeof want->payload);
    memcpy(want->payload, &fixed, sizeof fixed);
    if (length > 0u) memcpy(want->payload + sizeof fixed, text, length);
    want->kind = RESERVATIONS_ANSWERED;
    want->bytes = (uint32_t)(sizeof fixed + length);
}

void model_id(uint8_t identity[RESERVATIONS_ID_BYTES], bool event, uint8_t last) {
    static const uint8_t events[RESERVATIONS_ID_BYTES] = {0x6f, 0x1c, 0x2d, 0x3e, 0x4a, 0x5b, 0x4c, 0x6d,
                                                          0x8e, 0x7f, 0x0a, 0x1b, 0x2c, 0x3d, 0x4e, 0x00};
    static const uint8_t reservations[RESERVATIONS_ID_BYTES] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0x4d, 0x2a,
                                                                0x9f, 0x15, 0x88, 0x09, 0x4f, 0x3c, 0x4a, 0x00};
    memcpy(identity, event ? events : reservations, RESERVATIONS_ID_BYTES);
    identity[15] = last;
}

static uint64_t model_total(const model_call *call, model_count_fn count, bool with_cancelled) {
    int64_t night = call->chosen[1]->number;
    if (reserve_ask_model_given(call->chosen[0])) return count((unsigned)call->chosen[0]->number, with_cancelled);
    if (night == MODEL_NIGHT_BUSY) return count(MODEL_EVENT_WINTER, with_cancelled) + count(MODEL_EVENT_AFTER, with_cancelled);
    if (night == MODEL_NIGHT_QUIET) return count(MODEL_EVENT_QUIET, with_cancelled);
    return 0;
}

static void model_list(const model_call *call, model_count_fn count, reservations_answered *answered,
                       model_expect *want) {
    bool with_cancelled = call->chosen[2]->number != 0;
    uint64_t total = model_total(call, count, with_cancelled);
    uint64_t highest = total > 0u ? total - 1u : 0u;
    char text[96];
    if ((uint64_t)call->chosen[3]->number > highest) {
        snprintf(text, sizeof text, "offset: expected an integer from 0 to %llu", (unsigned long long)highest);
        answered->outcome = RESERVATIONS_OUTCOME_BAD_ARGUMENTS;
        model_answer(want, answered, text);
        return;
    }
    answered->target = reserve_ask_model_given(call->chosen[0]) ? RESERVATIONS_TARGET_EVENT : RESERVATIONS_TARGET_NIGHT;
    if (answered->target == RESERVATIONS_TARGET_EVENT) model_id(answered->event, true, (uint8_t)call->chosen[0]->number);
    if (answered->target == RESERVATIONS_TARGET_NIGHT) answered->night = (int32_t)call->chosen[1]->number;
    answered->include_cancelled = with_cancelled ? 1u : 0u;
    answered->offset = (uint32_t)call->chosen[3]->number;
    answered->outcome = RESERVATIONS_OUTCOME_READ;
    model_answer(want, answered, NULL);
}

uint8_t model_book_event(const model_call *call) {
    if (reserve_ask_model_given(call->chosen[0])) return (uint8_t)call->chosen[0]->number;
    return MODEL_EVENT_QUIET;
}

static void model_late(const model_call *call, reservations_answered *answered, uint8_t late, model_expect *want) {
    answered->outcome = RESERVATIONS_OUTCOME_REFUSED;
    answered->reason = late;
    if (call->tool == RESERVATIONS_TOOL_BOOK) model_id(answered->event, true, model_book_event(call));
    if (call->tool == RESERVATIONS_TOOL_UPDATE) model_id(answered->reservation, false, 1);
    model_answer(want, answered, NULL);
}

static void model_get(const model_call *call, model_count_fn count, reservations_answered *answered,
                      model_expect *want) {
    (void)call;
    (void)count;
    model_id(answered->reservation, false, 1);
    answered->outcome = RESERVATIONS_OUTCOME_READ;
    model_answer(want, answered, NULL);
}

static void model_request(const model_call *call, model_count_fn count, reservations_answered *answered,
                          model_expect *want) {
    (void)count;
    (void)answered;
    if (call->tool == RESERVATIONS_TOOL_BOOK) model_book_request(call, want);
    if (call->tool != RESERVATIONS_TOOL_BOOK) model_change_request(call, want);
}

typedef void (*model_finish_fn)(const model_call *call, model_count_fn count, reservations_answered *answered,
                                model_expect *want);

static const model_finish_fn model_finishers[RESERVATIONS_TOOL_COUNT] = {model_list,    model_get,     model_request,
                                                                         model_request, model_request, model_request};

void reserve_ask_model_expect_of(const model_call *call, const call_request *prefix, model_count_fn count, model_expect *want) {
    model_verdict verdict = model_judge(call);
    reservations_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *prefix;
    if (verdict.text != NULL) {
        answered.outcome = RESERVATIONS_OUTCOME_BAD_ARGUMENTS;
        model_answer(want, &answered, verdict.text);
        return;
    }
    if (verdict.late != 0u) {
        model_late(call, &answered, verdict.late, want);
        return;
    }
    model_finishers[call->tool](call, count, &answered, want);
    if (want->kind != RESERVATIONS_ANSWERED) memcpy(want->payload, prefix, sizeof *prefix);
}
