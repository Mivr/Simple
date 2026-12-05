#include "systems/money/books/view_devices/tests/view_devices_model.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { LAST_DAY = 84005, FIRST_TOOL = 12, LAST_TOOL = 15, DAY_TEXT = 16, MONTH_TEXT = 8 };

static char buffer[MODEL_TEXT_BYTES];
static size_t used;

void model_reset(void) {
    used = 0;
    buffer[0] = 0;
}

void model_put_bytes(const void *bytes, size_t length) {
    if (used + length >= sizeof buffer) length = sizeof buffer - 1u - used;
    memcpy(buffer + used, bytes, length);
    used += length;
    buffer[used] = 0;
}

void model_put(const char *literal) {
    model_put_bytes(literal, strlen(literal));
}

void model_u64(uint64_t value) {
    char digits[24];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0u);
    while (count > 0) model_put_bytes(&digits[--count], 1);
}

void model_cents(int64_t cents) {
    uint64_t size = cents < 0 ? 0u - (uint64_t)cents : (uint64_t)cents;
    char pair[3] = {(char)('0' + size % 100u / 10u), (char)('0' + size % 10u), 0};
    if (cents < 0) model_put("-");
    model_u64(size / 100u);
    model_put(".");
    model_put(pair);
}

void model_rate(uint16_t rate) {
    char pair[3] = {(char)('0' + rate % 100u / 10u), (char)('0' + rate % 10u), 0};
    model_u64(rate / 100u);
    model_put(".");
    model_put(pair);
}

static int32_t shown(int64_t day) {
    if (day < 0) return 0;
    return day > LAST_DAY ? LAST_DAY : (int32_t)day;
}

void model_date(int64_t day) {
    char text[DAY_TEXT];
    size_t length = eutime_day_to_text(shown(day), text, sizeof text);
    model_put_bytes(text, length);
}

void model_month(int64_t day) {
    char text[MONTH_TEXT];
    size_t length = eutime_month_to_text(eutime_month_first(shown(day)), text, sizeof text);
    model_put_bytes(text, length);
}

size_t model_length(void) {
    return used;
}

const char *model_chars(void) {
    return buffer;
}

int64_t model_magnitude(int64_t value) {
    if (value == INT64_MIN) return INT64_MAX;
    return value < 0 ? -value : value;
}

size_t model_held(size_t length, size_t most) {
    return length < most ? length : most;
}

static model_reply reply(bool is_error) {
    model_reply made = {.is_error = is_error, .text = {buffer, used}};
    return made;
}

static model_reply broken(void) {
    model_reset();
    model_put("the month-end tools are not available.\n");
    return reply(true);
}

static model_reply echoed(const model_call *call) {
    model_reset();
    model_put_bytes(call->tail, call->tail_bytes);
    model_put("\n");
    return reply(true);
}

static bool refusal_fits(const books_answered *answered, uint32_t tail_bytes) {
    bool named = answered->refusal == 1u || answered->refusal == 2u;
    if (answered->call.ticket.tool == MODEL_TOOL_SET) {
        if (answered->outcome == BOOKS_OUTCOME_REFUSED && named) return tail_bytes > 0u;
        return tail_bytes == 0u && (answered->outcome != BOOKS_OUTCOME_REFUSED || answered->refusal == 0u);
    }
    if (tail_bytes != 0u) return false;
    return answered->refusal == 0u || (answered->outcome == BOOKS_OUTCOME_REFUSED && answered->refusal == 3u);
}

static bool combination_ok(const books_answered *answered, uint32_t tail_bytes) {
    uint16_t tool = answered->call.ticket.tool;
    bool wrote = answered->outcome >= BOOKS_OUTCOME_DONE && answered->outcome <= BOOKS_OUTCOME_REFUSED;
    if (tool == MODEL_TOOL_SET || tool == MODEL_TOOL_REPORT) return wrote && refusal_fits(answered, tail_bytes);
    if (answered->outcome != BOOKS_OUTCOME_READ || tail_bytes != 0u) return false;
    return answered->month_day >= 0 && answered->month_day <= BOOKS_DAY_MAX;
}

static void render(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    model_reset();
    switch (answered->call.ticket.tool) {
    case MODEL_TOOL_LIST: model_list(state, answered); break;
    case MODEL_TOOL_SET: model_set(state, call); break;
    case MODEL_TOOL_REPORT: model_report(state, answered); break;
    default: model_month_tool(state, answered); break;
    }
}

static model_reply text_reply(const model_call *call) {
    return call->tail_bytes == 0u ? broken() : echoed(call);
}

model_reply model_answered(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    model_reply silent = {.silent = true};
    if (tool < FIRST_TOOL || tool > LAST_TOOL) return silent;
    if (answered->text_bytes != call->tail_bytes) return broken();
    if (text) return text_reply(call);
    if (state->fiscal == NULL || state->months == NULL || state->sales == NULL) return broken();
    if (!combination_ok(answered, call->tail_bytes)) return broken();
    render(state, call);
    return reply(answered->outcome == BOOKS_OUTCOME_REFUSED);
}
