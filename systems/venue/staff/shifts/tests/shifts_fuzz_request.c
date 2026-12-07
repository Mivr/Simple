#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_fuzz.h"

static shifts_roster expected;

static staff_answered_shifts answer_at(uint32_t index) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    fuzz_require(fuzz_out_kind(index) == STAFF_ANSWERED_SHIFTS);
    memcpy(&answered, fuzz_out_payload(index), sizeof answered);
    return answered;
}

static uint8_t rejection_at(uint32_t index) {
    staff_shift_refusal refusal;
    fuzz_require(fuzz_out_kind(index) == STAFF_SHIFTS_REJECTED);
    memcpy(&refusal, fuzz_out_payload(index), sizeof refusal);
    return refusal.reason;
}

static bool same_lower(const char *left, const char *right) {
    size_t left_bytes = shifts_text_length(left, SHIFTS_NAME_BYTES);
    size_t right_bytes = shifts_text_length(right, SHIFTS_NAME_BYTES);
    if (left_bytes != right_bytes) return false;
    for (size_t index = 0; index < left_bytes; index++) {
        char first = left[index] >= 'A' && left[index] <= 'Z' ? (char)(left[index] + 32) : left[index];
        char second = right[index] >= 'A' && right[index] <= 'Z' ? (char)(right[index] + 32) : right[index];
        if (first != second) return false;
    }
    return true;
}

static bool position_set(const shifts_roster *roster, uint8_t number) {
    return number >= 1 && number <= SHIFTS_POSITIONS_CAP && roster->position[number - 1u].number == number;
}

static uint8_t first_named(const shifts_roster *before, const char *name) {
    for (uint8_t number = 1; number <= SHIFTS_POSITIONS_CAP; number++) {
        if (position_set(before, number) && same_lower(before->position[number - 1u].name, name)) return number;
    }
    return 0;
}

static uint8_t lowest_free(const shifts_roster *before) {
    for (uint8_t number = 1; number <= SHIFTS_POSITIONS_CAP; number++) {
        if (!position_set(before, number)) return number;
    }
    return 0;
}

static bool pay_valid(int32_t pay_cents) {
    return pay_cents == -1 || (pay_cents >= 0 && pay_cents <= SHIFTS_PAY_MAX_CENTS);
}

static bool position_asked_for_is_unknown(const shifts_roster *before, uint8_t number) {
    return number > SHIFTS_POSITIONS_CAP || (number != 0 && !position_set(before, number));
}

static uint8_t position_reason(const shifts_roster *before, const staff_put_position *request) {
    uint8_t named;
    if (position_asked_for_is_unknown(before, request->position)) return STAFF_SHIFT_REASON_NO_POSITION;
    if (!fuzz_name_valid(request->name)) return STAFF_SHIFT_REASON_BAD_TEXT;
    if (!pay_valid(request->pay_cents)) return STAFF_SHIFT_REASON_BAD_PAY;
    named = first_named(before, request->name);
    if (named != 0 && named != request->position) return STAFF_SHIFT_REASON_NAME_TAKEN;
    return request->position == 0 && lowest_free(before) == 0 ? STAFF_SHIFT_REASON_FULL_POSITIONS : 0;
}

static void check_refusal(const shifts_roster *before, uint8_t reason) {
    fuzz_require(fuzz_out_count() == 2 && rejection_at(0) == reason);
    fuzz_require(answer_at(1).outcome == STAFF_OUTCOME_REFUSED && answer_at(1).reason == reason && answer_at(1).holder == 0);
    memcpy(&expected, before, sizeof expected);
    expected.n_rejected = before->n_rejected < UINT32_MAX ? before->n_rejected + 1u : UINT32_MAX;
    fuzz_require(!fuzz_folded() || memcmp(&expected, bench_roster(), sizeof expected) == 0);
}

static void check_position_fact(const shifts_roster *before, const staff_put_position *request) {
    staff_position fact;
    uint8_t number;
    fuzz_require(fuzz_out_count() == 2 && fuzz_out_kind(0) == STAFF_SHIFTS_POSITION_SET);
    memcpy(&fact, fuzz_out_payload(0), sizeof fact);
    fuzz_require(answer_at(1).outcome == STAFF_OUTCOME_CHANGED);
    number = request->position != 0 ? request->position : lowest_free(before);
    fuzz_require(fact.position == number && answer_at(1).position == number);
    fuzz_require(answer_at(1).holder == (request->position == 0 ? 1u : 0u));
    fuzz_require(fact.pay_cents == request->pay_cents && memcmp(fact.name, request->name, SHIFTS_NAME_BYTES) == 0);
}

static void check_position_change(const shifts_roster *before, const staff_put_position *request) {
    uint8_t number = request->position;
    bool same = number != 0 && position_set(before, number) && before->position[number - 1u].pay_cents == request->pay_cents &&
                memcmp(before->position[number - 1u].name, request->name, SHIFTS_NAME_BYTES) == 0;
    if (same) {
        fuzz_require(fuzz_out_count() == 1 && answer_at(0).outcome == STAFF_OUTCOME_UNCHANGED && answer_at(0).holder == 0);
        fuzz_require(memcmp(before, bench_roster(), sizeof *before) == 0);
        return;
    }
    check_position_fact(before, request);
}

static void check_position(const shifts_roster *before, const staff_put_position *request) {
    uint8_t reason = position_reason(before, request);
    if (reason != 0) check_refusal(before, reason);
    else check_position_change(before, request);
}

static bool series_in_calendar(const uint8_t series[STAFF_ID_BYTES]) {
    const venue_calendar_calendar *calendar = shifts_bench_calendar();
    for (uint32_t index = 0; index < VENUE_CALENDAR_SERIES_CAP; index++) {
        if (!shifts_bytes_zero(series, STAFF_ID_BYTES) && shifts_same_id(calendar->series[index].series_id, series)) return true;
    }
    return false;
}

static bool offset_valid(int16_t offset) {
    return offset >= -1440 && offset <= 1440;
}

static uint8_t line_reason(const shifts_roster *before, const shifts_line *lines, unsigned count) {
    unsigned heads = 0;
    for (unsigned index = 0; index < count; index++) {
        if (!position_set(before, lines[index].position)) return STAFF_SHIFT_REASON_NO_POSITION;
    }
    for (unsigned index = 0; index < count; index++) {
        heads += lines[index].count;
        if (lines[index].count == 0 || lines[index].count > SHIFTS_DEFAULT_SHIFTS_CAP) return STAFF_SHIFT_REASON_BAD_DEFAULTS;
    }
    for (unsigned index = 0; index < count; index++) {
        if (!offset_valid(lines[index].start_offset) || !offset_valid(lines[index].end_offset)) {
            return STAFF_SHIFT_REASON_BAD_TIME;
        }
    }
    return heads > SHIFTS_DEFAULT_SHIFTS_CAP ? STAFF_SHIFT_REASON_BAD_DEFAULTS : 0;
}

static uint8_t defaults_reason(const shifts_roster *before, const staff_put_defaults *request, const shifts_line *lines) {
    uint8_t reason = line_reason(before, lines, request->line_count);
    if (reason != 0 || request->line_count == 0) return reason;
    return series_in_calendar(request->series) ? 0 : STAFF_SHIFT_REASON_NO_SERIES;
}

static bool defaults_same(const shifts_roster *before, const staff_put_defaults *request, const shifts_line *lines) {
    const shifts_series *held = shifts_defaults_of(before, request->series);
    if (request->line_count == 0) return held == NULL;
    return held != NULL && held->n_lines == request->line_count &&
           memcmp(held->line, lines, sizeof lines[0] * request->line_count) == 0;
}

static void check_defaults_change(const shifts_roster *before, const staff_put_defaults *request, const shifts_line *lines) {
    staff_defaults fact;
    if (defaults_same(before, request, lines)) {
        fuzz_require(fuzz_out_count() == 1 && answer_at(0).outcome == STAFF_OUTCOME_UNCHANGED && answer_at(0).holder == 0);
        fuzz_require(memcmp(before, bench_roster(), sizeof *before) == 0);
        return;
    }
    fuzz_require(fuzz_out_count() == 2 && fuzz_out_kind(0) == STAFF_SHIFTS_DEFAULTS_SET);
    fuzz_require(answer_at(1).outcome == STAFF_OUTCOME_CHANGED && answer_at(1).holder == 0);
    memcpy(&fact, fuzz_out_payload(0), sizeof fact);
    fuzz_require(fact.line_count == request->line_count && shifts_same_id(fact.series, request->series));
    fuzz_require(memcmp(fuzz_out_payload(0) + sizeof fact, lines, sizeof lines[0] * request->line_count) == 0);
}

static void check_defaults(const shifts_roster *before, const unsigned char *payload) {
    staff_put_defaults request;
    shifts_line lines[SHIFTS_LINES_CAP];
    uint8_t reason;
    memcpy(&request, payload, sizeof request);
    memcpy(lines, payload + sizeof request, sizeof lines[0] * request.line_count);
    reason = defaults_reason(before, &request, lines);
    if (reason != 0) check_refusal(before, reason);
    else check_defaults_change(before, &request, lines);
}

void fuzz_check_request(const shifts_roster *before, uint16_t kind, const unsigned char *payload) {
    staff_put_position position;
    call_request call;
    memcpy(&call, payload, sizeof call);
    if (!shifts_call_holds(&call)) {
        fuzz_require(fuzz_out_count() == 0 && memcmp(before, bench_roster(), sizeof *before) == 0);
        return;
    }
    memcpy(&position, payload, sizeof position);
    if (kind == STAFF_SHIFTS_PUT_POSITION) check_position(before, &position);
    else check_defaults(before, payload);
}
