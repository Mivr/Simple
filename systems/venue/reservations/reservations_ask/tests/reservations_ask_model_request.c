#include <string.h>

#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_model.h"

typedef struct model_text {
    const char *ptr;
    size_t len;
} model_text;

static char model_letters[MODEL_TAIL_CAP];

static model_text model_value(const model_pick *pick) {
    model_text value = {NULL, 0};
    if (pick->repeat > 0u) {
        memset(model_letters, 'a', sizeof model_letters);
        value.ptr = model_letters;
        value.len = pick->repeat;
        return value;
    }
    if (pick->json == NULL || pick->json[0] != '"') return value;
    value.ptr = pick->json + 1;
    value.len = strlen(pick->json) - 2u;
    return value;
}

static void model_table(char table[RESERVATIONS_TABLE_BYTES], const model_pick *pick) {
    model_text value = model_value(pick);
    memset(table, 0, RESERVATIONS_TABLE_BYTES);
    if (value.len > 0u && value.len <= RESERVATIONS_TABLE_BYTES) memcpy(table, value.ptr, value.len);
}

static uint32_t model_append(model_expect *want, uint32_t used, const model_pick *pick) {
    model_text value = model_value(pick);
    if (value.len == 0u || used + value.len > sizeof want->payload) return used;
    memcpy(want->payload + used, value.ptr, value.len);
    return used + (uint32_t)value.len;
}

void model_book_request(const model_call *call, model_expect *want) {
    reservations_book request;
    uint32_t used = RESERVATIONS_BOOK_BYTES;
    memset(&request, 0, sizeof request);
    memset(want->payload, 0, sizeof want->payload);
    model_id(request.event, true, model_book_event(call));
    model_table(request.table, call->chosen[2]);
    request.party = (uint8_t)call->chosen[3]->number;
    request.arrival_min = (uint16_t)call->chosen[4]->number;
    memcpy(request.lang, reserve_ask_model_given(call->chosen[9]) ? model_value(call->chosen[9]).ptr : "en", 2);
    request.name_bytes = (uint16_t)model_value(call->chosen[5]).len;
    request.phone_bytes = (uint16_t)model_value(call->chosen[6]).len;
    request.email_bytes = (uint16_t)model_value(call->chosen[7]).len;
    request.notes_bytes = (uint16_t)model_value(call->chosen[8]).len;
    for (size_t member = 5; member <= 8u; member++) used = model_append(want, used, call->chosen[member]);
    memcpy(want->payload, &request, sizeof request);
    want->kind = RESERVATIONS_BOOK;
    want->bytes = used;
}

static uint8_t model_fields(const model_call *call) {
    static const uint8_t bits[4] = {RESERVATIONS_CHANGE_TABLE, RESERVATIONS_CHANGE_PARTY, RESERVATIONS_CHANGE_ARRIVAL,
                                    RESERVATIONS_CHANGE_NOTES};
    uint8_t fields = 0;
    for (size_t member = 1; member <= 4u; member++) {
        if (reserve_ask_model_given(call->chosen[member])) fields = (uint8_t)(fields | bits[member - 1u]);
    }
    return fields;
}

static void model_update(const model_call *call, model_expect *want) {
    reservations_update request;
    uint32_t used = RESERVATIONS_UPDATE_BYTES;
    memset(&request, 0, sizeof request);
    model_id(request.reservation, false, 1);
    request.fields = model_fields(call);
    if (reserve_ask_model_given(call->chosen[1])) model_table(request.table, call->chosen[1]);
    request.party = (uint8_t)call->chosen[2]->number;
    request.arrival_min = (uint16_t)call->chosen[3]->number;
    request.notes_bytes = (uint16_t)model_value(call->chosen[4]).len;
    used = model_append(want, used, call->chosen[4]);
    memcpy(want->payload, &request, sizeof request);
    want->kind = RESERVATIONS_UPDATE;
    want->bytes = used;
}

static void model_cancel(const model_call *call, model_expect *want) {
    reservations_cancel request;
    memset(&request, 0, sizeof request);
    model_id(request.reservation, false, 1);
    request.reason_bytes = (uint16_t)model_value(call->chosen[1]).len;
    want->bytes = model_append(want, RESERVATIONS_CANCEL_BYTES, call->chosen[1]);
    memcpy(want->payload, &request, sizeof request);
    want->kind = RESERVATIONS_CANCEL;
}

void model_change_request(const model_call *call, model_expect *want) {
    reservations_reinstate request;
    memset(want->payload, 0, sizeof want->payload);
    if (call->tool == RESERVATIONS_TOOL_UPDATE) {
        model_update(call, want);
        return;
    }
    if (call->tool == RESERVATIONS_TOOL_CANCEL) {
        model_cancel(call, want);
        return;
    }
    memset(&request, 0, sizeof request);
    model_id(request.reservation, false, 1);
    memcpy(want->payload, &request, sizeof request);
    want->kind = RESERVATIONS_REINSTATE;
    want->bytes = sizeof request;
}
