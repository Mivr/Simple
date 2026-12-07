#include <string.h>

#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_model.h"

typedef struct model_result {
    calendar_answered answered;
    const char *text;
} model_result;

static const char upcoming_unknown[] = "unknown argument; the arguments are limit and brand";
static const char find_unknown[] =
    "unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset";

static void fail(model_result *result, const char *text) {
    if (result->text == NULL) result->text = text;
}

static int hex_digit(char symbol) {
    if (symbol >= '0' && symbol <= '9') return symbol - '0';
    if (symbol >= 'a' && symbol <= 'f') return symbol - 'a' + 10;
    if (symbol >= 'A' && symbol <= 'F') return symbol - 'A' + 10;
    return -1;
}

bool calendar_ask_model_uuid(const char *text, uint8_t identity[16]) {
    uint8_t parsed[16];
    size_t place = 0;
    if (strlen(text) != 36u) return false;
    for (size_t index = 0; index < 16u; index++) {
        if (place == 8u || place == 13u || place == 18u || place == 23u) {
            if (text[place] != '-') return false;
            place++;
        }
        if (hex_digit(text[place]) < 0 || hex_digit(text[place + 1u]) < 0) return false;
        parsed[index] = (uint8_t)(hex_digit(text[place]) * 16 + hex_digit(text[place + 1u]));
        place += 2u;
    }
    memcpy(identity, parsed, sizeof parsed);
    return true;
}

static bool same_letters(const char *stored, size_t capacity, const char *asked) {
    size_t length = 0;
    while (length < capacity && stored[length] != '\0') length++;
    if (length != strlen(asked)) return false;
    for (size_t index = 0; index < length; index++) {
        char left = stored[index] >= 'A' && stored[index] <= 'Z' ? (char)(stored[index] + 32) : stored[index];
        char right = asked[index] >= 'A' && asked[index] <= 'Z' ? (char)(asked[index] + 32) : asked[index];
        if (left != right) return false;
    }
    return true;
}

static uint8_t brand_slot(const venue_calendar_calendar *calendar, const char *asked) {
    for (size_t slot = 0; slot < 8u; slot++) {
        if (calendar->brands[slot].brand == 0u) continue;
        if (same_letters(calendar->brands[slot].name, sizeof calendar->brands[slot].name, asked)) {
            return (uint8_t)(slot + 1u);
        }
    }
    return 0;
}

static bool first_of_its_id(const venue_calendar_calendar *calendar, size_t index) {
    static const uint8_t zero[16];
    if (memcmp(calendar->series[index].series_id, zero, 16) == 0) return false;
    for (size_t earlier = 0; earlier < index; earlier++) {
        if (memcmp(calendar->series[earlier].series_id, calendar->series[index].series_id, 16) == 0) return false;
    }
    return true;
}

static size_t series_named(const venue_calendar_calendar *calendar, const char *asked, uint8_t identity[16]) {
    size_t found = 0;
    if (asked[0] == '\0') return 0;
    for (size_t index = 0; index < 64u; index++) {
        if (!first_of_its_id(calendar, index)) continue;
        if (!same_letters(calendar->series[index].name, sizeof calendar->series[index].name, asked)) continue;
        memcpy(identity, calendar->series[index].series_id, 16);
        found++;
    }
    return found;
}

static void brand_of(const model_call *call, const venue_calendar_calendar *calendar, model_result *result) {
    if (call->brand->shape == MODEL_ABSENT) return;
    if (call->brand->shape == MODEL_WRONG) fail(result, "brand must be a string");
    if (call->brand->shape != MODEL_TEXT) return;
    result->answered.brand = brand_slot(calendar, call->brand->text);
    if (result->answered.brand == 0u) fail(result, "unknown brand");
}

static void upcoming(const model_call *call, const venue_calendar_calendar *calendar, model_result *result) {
    result->answered.outcome = CALENDAR_OUTCOME_UPCOMING;
    result->answered.limit = 20;
    if (call->unknown) fail(result, upcoming_unknown);
    if (call->limit->shape == MODEL_WRONG) fail(result, "limit must be an integer from 1 to 50");
    if (call->limit->shape == MODEL_GOOD) result->answered.limit = (uint8_t)call->limit->number;
    brand_of(call, calendar, result);
}

static void presence(const model_call *call, model_result *result) {
    bool date = call->date->shape != MODEL_ABSENT;
    bool from = call->from->shape != MODEL_ABSENT;
    bool until = call->until->shape != MODEL_ABSENT;
    if (date && (from || until)) fail(result, "give either date or from_date and to_date, not both");
    if (!date && !from && !until) fail(result, "give date, or from_date and to_date");
    if (!date && from != until) fail(result, "from_date and to_date go together");
}

static void nights(const model_call *call, model_result *result) {
    presence(call, result);
    if (call->date->shape != MODEL_ABSENT) {
        if (call->date->shape != MODEL_GOOD) fail(result, "date must be a date as YYYY-MM-DD");
        result->answered.first_night = (int32_t)call->date->number;
        result->answered.last_night = (int32_t)call->date->number;
        return;
    }
    result->answered.outcome = CALENDAR_OUTCOME_FOUND_RANGE;
    if (call->from->shape == MODEL_WRONG) fail(result, "from_date must be a date as YYYY-MM-DD");
    if (call->until->shape == MODEL_WRONG) fail(result, "to_date must be a date as YYYY-MM-DD");
    result->answered.first_night = (int32_t)call->from->number;
    result->answered.last_night = (int32_t)call->until->number;
    if (call->until->number < call->from->number) fail(result, "to_date must not be before from_date");
    if (call->until->number - call->from->number + 1 > 62) fail(result, "the range is at most 62 nights");
}

static void series_of(const model_call *call, const venue_calendar_calendar *calendar, model_result *result) {
    size_t found = 0;
    if (call->series->shape == MODEL_ABSENT) return;
    if (call->series->shape == MODEL_WRONG) fail(result, "series_id must be a string");
    if (call->series->shape != MODEL_TEXT) return;
    result->answered.series_given = 1;
    if (calendar_ask_model_uuid(call->series->text, result->answered.series_id)) return;
    found = series_named(calendar, call->series->text, result->answered.series_id);
    if (found == 0u) fail(result, "unknown series");
    if (found > 1u) fail(result, "more than one series has that name; give its id");
}

static void find(const model_call *call, const venue_calendar_calendar *calendar, model_result *result) {
    result->answered.outcome = CALENDAR_OUTCOME_FOUND;
    if (call->unknown) fail(result, find_unknown);
    nights(call, result);
    brand_of(call, calendar, result);
    series_of(call, calendar, result);
    if (call->offset->shape == MODEL_WRONG) fail(result, "offset must be an integer, 0 or more");
    if (call->offset->shape == MODEL_GOOD) result->answered.offset = call->offset->number;
}

static void listing(const model_call *call, model_result *result) {
    result->answered.outcome = CALENDAR_OUTCOME_SERIES;
    if (call->unknown || call->date->shape != MODEL_ABSENT) fail(result, "list_series takes no arguments");
}

void calendar_ask_model_expect_of(const model_call *call, const call_request *prefix, const venue_calendar_calendar *calendar,
                     model_expect *want) {
    model_result result;
    size_t length = 0;
    memset(&result, 0, sizeof result);
    if (call->tool == MODEL_UPCOMING) upcoming(call, calendar, &result);
    if (call->tool == MODEL_FIND) find(call, calendar, &result);
    if (call->tool == MODEL_SERIES) listing(call, &result);
    if (result.text != NULL) {
        memset(&result.answered, 0, sizeof result.answered);
        result.answered.outcome = CALENDAR_OUTCOME_BAD_ARGUMENTS;
        length = strlen(result.text);
    }
    result.answered.call = *prefix;
    result.answered.text_bytes = (uint16_t)length;
    memset(want, 0, sizeof *want);
    memcpy(want->payload, &result.answered, sizeof result.answered);
    if (length > 0u) memcpy(want->payload + sizeof result.answered, result.text, length);
    want->bytes = (uint32_t)(sizeof result.answered + length);
}
