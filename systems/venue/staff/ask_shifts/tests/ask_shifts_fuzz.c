#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/tests/ask_shifts_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 700, RAW_TOOLS = 20, LINE_HEADS_MAX = 12 };

static const char internal_failure[] = "the staff data is not available";
static char json[MODEL_JSON_CAP];
static model_expect want;

static void check_answered(const call_request *call, const unsigned char *payload, uint32_t bytes) {
    staff_answered_shifts answered;
    const unsigned char *text = payload + sizeof answered;
    ask_shifts_fuzz_require(bytes >= sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    ask_shifts_fuzz_require(answered.text_bytes == bytes - sizeof answered && answered.target <= STAFF_TARGET_LAST);
    ask_shifts_fuzz_require(answered.outcome != STAFF_OUTCOME_CHANGED && answered.reason == 0u);
    if (answered.outcome == STAFF_OUTCOME_READ || answered.outcome == STAFF_OUTCOME_UNCHANGED) {
        ask_shifts_fuzz_require(answered.text_bytes == 0u);
    }
    if (answered.outcome == STAFF_OUTCOME_UNCHANGED) {
        ask_shifts_fuzz_require(call->ticket.tool == STAFF_TOOL_SET_POSITION && answered.position >= 1u);
    }
    if (answered.outcome == STAFF_OUTCOME_BAD_ARGUMENTS) {
        ask_shifts_fuzz_require(answered.text_bytes > 0u && memchr(text, '\n', answered.text_bytes) == NULL);
    }
    if (answered.outcome == STAFF_OUTCOME_REFUSED) {
        ask_shifts_fuzz_require(answered.text_bytes == strlen(internal_failure));
        ask_shifts_fuzz_require(memcmp(text, internal_failure, answered.text_bytes) == 0);
    }
}

static bool offset_holds(int16_t offset) {
    return offset >= -SHIFTS_OFFSET_MAX_MIN && offset <= SHIFTS_OFFSET_MAX_MIN;
}

static void check_fixed(const staff_put_shift *put) {
    bool times = (put->fix & STAFF_FIX_TIMES) != 0u;
    bool pay = (put->fix & STAFF_FIX_PAY) != 0u;
    ask_shifts_fuzz_require(put->fix <= STAFF_FIX_ALL);
    ask_shifts_fuzz_require(times || (put->start_offset == 0 && put->end_offset == 0));
    ask_shifts_fuzz_require(pay || put->pay_cents == 0);
    ask_shifts_fuzz_require(!pay || (put->pay_cents >= SHIFTS_NO_PAY && put->pay_cents <= SHIFTS_PAY_MAX_CENTS));
}

static void check_put(uint16_t kind, const unsigned char *payload, uint32_t bytes) {
    staff_put_shift put;
    ask_shifts_fuzz_require(bytes >= sizeof put);
    memcpy(&put, payload, sizeof put);
    ask_shifts_fuzz_require(bytes == sizeof put + put.note_bytes && put.note_bytes <= SHIFTS_NOTE_BYTES);
    ask_shifts_fuzz_require(put.note_given <= 1u && (put.note_given == 1u || put.note_bytes == 0u));
    ask_shifts_fuzz_require(put.position >= 1u && put.position <= SHIFTS_POSITIONS_CAP);
    check_fixed(&put);
    if (kind == STAFF_SHIFTS_ASSIGN) ask_shifts_fuzz_require(put.slot >= 1u && put.person >= 1u);
    if (kind == STAFF_SHIFTS_ADD) ask_shifts_fuzz_require(put.slot == 0u);
}

static void check_defaults(const unsigned char *payload, uint32_t bytes) {
    staff_put_defaults put;
    staff_request_line line;
    unsigned heads = 0;
    ask_shifts_fuzz_require(bytes >= sizeof put);
    memcpy(&put, payload, sizeof put);
    ask_shifts_fuzz_require(put.line_count <= STAFF_LINES_MAX && bytes == sizeof put + put.line_count * sizeof line);
    for (uint16_t index = 0; index < put.line_count; index++) {
        memcpy(&line, payload + sizeof put + index * sizeof line, sizeof line);
        ask_shifts_fuzz_require(line.position >= 1u && line.position <= SHIFTS_POSITIONS_CAP);
        ask_shifts_fuzz_require(line.count >= 1u && line.count <= LINE_HEADS_MAX);
        ask_shifts_fuzz_require(offset_holds(line.start_offset) && offset_holds(line.end_offset));
        heads += line.count;
    }
    ask_shifts_fuzz_require(heads <= LINE_HEADS_MAX);
}

static void check_key(const fuzz_delivered *seen) {
    staff_shift_key key;
    ask_shifts_fuzz_require(seen->bytes == sizeof key);
    memcpy(&key, seen->payload, sizeof key);
    ask_shifts_fuzz_require(key.position >= 1u && key.slot >= 1u);
}

static void check_position(const fuzz_delivered *seen) {
    staff_put_position position;
    ask_shifts_fuzz_require(seen->bytes == sizeof position);
    memcpy(&position, seen->payload, sizeof position);
    ask_shifts_fuzz_require(position.position <= SHIFTS_POSITIONS_CAP && position.name[0] != 0);
}

static void check_output(const call_request *call, const fuzz_delivered *seen) {
    ask_shifts_fuzz_require(seen->count == 1u && seen->bytes >= sizeof *call);
    ask_shifts_fuzz_require(memcmp(seen->payload, call, sizeof *call) == 0);
    ask_shifts_fuzz_require(seen->kind >= STAFF_SHIFTS_PUT_POSITION && seen->kind <= STAFF_ANSWERED_SHIFTS);
    if (seen->kind == STAFF_ANSWERED_SHIFTS) check_answered(call, seen->payload, seen->bytes);
    if (seen->kind == STAFF_SHIFTS_ASSIGN || seen->kind == STAFF_SHIFTS_ADD) {
        check_put(seen->kind, seen->payload, seen->bytes);
    }
    if (seen->kind == STAFF_SHIFTS_UNASSIGN || seen->kind == STAFF_SHIFTS_REMOVE) check_key(seen);
    if (seen->kind == STAFF_SHIFTS_PUT_DEFAULTS) check_defaults(seen->payload, seen->bytes);
    if (seen->kind == STAFF_SHIFTS_PUT_POSITION) check_position(seen);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static void check_raw(const call_request *call, const fuzz_sending *send, const fuzz_delivered *seen) {
    staff_answered_shifts answered;
    uint16_t tool = call->ticket.tool;
    if (!envelope_holds(call) || (tool >= STAFF_TOOL_LIST_CONTRACTS && tool < STAFF_TOOL_COUNT)) {
        ask_shifts_fuzz_require(seen->count == 0u);
        return;
    }
    check_output(call, seen);
    if (tool < STAFF_TOOL_COUNT && call->args_bytes == send->tail_bytes) return;
    ask_shifts_fuzz_require(seen->kind == STAFF_ANSWERED_SHIFTS);
    memcpy(&answered, seen->payload, sizeof answered);
    ask_shifts_fuzz_require(answered.outcome == STAFF_OUTCOME_REFUSED);
}

static void perturb(call_request *call, const uint8_t *data) {
    const uint16_t systems[] = {0, 1, CALL_SYSTEM_MAX, CALL_SYSTEM_MAX + 1u};
    const uint16_t slots[] = {0, 1, CALL_SLOT_MAX, CALL_SLOT_MAX + 1u};
    call->ticket.caller = (uint8_t)(data[6] % 6u);
    call->ticket.reserved = (uint8_t)(data[7] % 3u == 0u ? data[8] : 0u);
    call->address.system = systems[data[9] % 4u];
    call->address.slot = slots[data[10] % 4u];
    call->ticket.person = (uint32_t)data[11] << (data[12] % 32u);
}

static void run_raw(const uint8_t *data, size_t size) {
    fuzz_delivered seen;
    fuzz_sending send = {.tail = data + HEADER_BYTES, .flags = data[0]};
    call_request call;
    send.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
    call = ask_shifts_bench_call((uint16_t)(data[1] % RAW_TOOLS), send.tail_bytes);
    if ((data[0] & 4u) != 0u) perturb(&call, data);
    if ((data[0] & 8u) != 0u) call.ticket.tool = (uint16_t)(data[2] | (data[3] << 8));
    if ((data[0] & 0x40u) != 0u) call.args_bytes = (uint32_t)(data[4] | (data[5] << 8));
    if (!fuzz_deliver(&call, &send, &seen)) return;
    check_raw(&call, &send, &seen);
}

static void run_structured(const uint8_t *data) {
    model_call call;
    call_request prefix;
    fuzz_delivered seen;
    shifts_reader reader = fuzz_reader();
    fuzz_sending send = {.tail = (const unsigned char *)json, .flags = data[0]};
    model_choose(&call, data[1], data + 2, data[13]);
    send.tail_bytes = model_json(&call, json, sizeof json);
    ask_shifts_fuzz_require(send.tail_bytes > 0u);
    prefix = ask_shifts_bench_call(call.tool, send.tail_bytes);
    if (call.person == 0u) prefix.ticket.person = 0;
    ask_shifts_fuzz_require(fuzz_deliver(&prefix, &send, &seen));
    check_output(&prefix, &seen);
    memset(&want, 0, sizeof want);
    model_expect_of(&call, &reader, &prefix, &want);
    ask_shifts_fuzz_require(seen.kind == want.kind && seen.bytes == want.bytes);
    ask_shifts_fuzz_require(memcmp(seen.payload, want.payload, want.bytes) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    fuzz_prepare(data);
    if ((data[0] & 1u) != 0u) {
        run_structured(data);
    } else {
        run_raw(data, size);
    }
    return 0;
}
