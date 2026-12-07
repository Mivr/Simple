#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_bench.h"
#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 700, STORED_MAX = 12, TAIL_BYTES = 128, SERIES_IDS = 12 };

static const int64_t extremes[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, INT64_MAX - 1, INT64_MAX};
static const char internal_failure[] = "the calendar is not available";

typedef struct delivered {
    uint32_t count;
    uint16_t kind;
    uint16_t reserved;
    const unsigned char *payload;
    uint32_t bytes;
    uint32_t spare;
} delivered;

typedef struct sending {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint8_t flags;
    uint8_t reserved[3];
} sending;

static char json[MODEL_JSON_CAP];
static ask_bench_book direct_book;
static venue_calendar_calendar staged;
static model_expect want;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t next_random(uint64_t *state) {
    uint64_t mixed = (*state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

static uint64_t pick_of(uint64_t *state, uint64_t count) {
    return next_random(state) % count;
}

static void series_id_of(uint8_t identity[16], uint64_t choice) {
    if (choice == 0u) {
        memset(identity, 0, 16);
        return;
    }
    ask_bench_series_id(identity, (unsigned)choice);
}

static void fold_brand(uint64_t *state) {
    unsigned char buffer[TAIL_BYTES] = {0};
    const char *name = model_brand_names[pick_of(state, MODEL_BRAND_NAMES)];
    size_t length = strlen(name);
    calendar_brand_set fixed = {.brand = (uint8_t)(pick_of(state, 4) == 0 ? next_random(state) : pick_of(state, 10)),
                                .name_bytes = (uint8_t)length, .url_bytes = (uint8_t)pick_of(state, 4)};
    memcpy(buffer, &fixed, sizeof fixed);
    memcpy(buffer + sizeof fixed, name, length);
    require(ask_bench_fold(CALENDAR_BRAND_SET, buffer, (uint32_t)(sizeof fixed + length + fixed.url_bytes), true) ==
            EVTEST_OK);
}

static void fold_series(uint64_t *state) {
    unsigned char buffer[TAIL_BYTES] = {0};
    const char *name = model_series_names[pick_of(state, MODEL_SERIES_NAMES)];
    size_t length = strlen(name);
    calendar_put_series fixed = {.name_bytes = (uint16_t)length};
    series_id_of(fixed.series_id, pick_of(state, SERIES_IDS));
    memcpy(buffer, &fixed, sizeof fixed);
    memcpy(buffer + sizeof fixed, name, length);
    require(ask_bench_fold(CALENDAR_SERIES_SET, buffer, (uint32_t)(sizeof fixed + length), true) == EVTEST_OK);
}

static void fold_other(uint64_t *state) {
    calendar_drop_series dropped;
    calendar_event_set core;
    size_t count = sizeof extremes / sizeof extremes[0];
    if (pick_of(state, 2) == 0) {
        series_id_of(dropped.series_id, pick_of(state, SERIES_IDS));
        require(ask_bench_fold(CALENDAR_SERIES_REMOVED, &dropped, sizeof dropped, true) == EVTEST_OK);
        return;
    }
    memset(&core, 0, sizeof core);
    core.event_id[0] = (uint8_t)next_random(state);
    core.start_utc = extremes[pick_of(state, count)];
    core.end_utc = extremes[pick_of(state, count)];
    core.brand = (uint8_t)next_random(state);
    core.status = (uint8_t)next_random(state);
    require(ask_bench_fold(CALENDAR_EVENT_SET, &core, sizeof core, true) == EVTEST_OK);
}

static void stage_extremes(uint64_t *state) {
    memcpy(&staged, ask_bench_calendar(), sizeof staged);
    for (size_t slot = 0; slot < VENUE_CALENDAR_BRANDS_CAP; slot++) {
        if (pick_of(state, 3) == 0) staged.brands[slot].brand = (uint8_t)next_random(state);
        if (pick_of(state, 4) == 0) memset(staged.brands[slot].name, 'P', sizeof staged.brands[slot].name);
    }
    for (size_t index = 0; index < VENUE_CALENDAR_SERIES_CAP; index += 1u + pick_of(state, 8)) {
        series_id_of(staged.series[index].series_id, pick_of(state, SERIES_IDS));
        memset(staged.series[index].name, 's', sizeof staged.series[index].name);
        if (pick_of(state, 2) == 0) memcpy(staged.series[index].name, "Doubled", 8);
    }
    staged.n_series = (uint32_t)next_random(state);
    staged.n_events = (uint32_t)next_random(state);
    require(evtest_kit_preset(calendar_ask_bench_kit(), "venue.calendar", &staged, sizeof staged) == EVTEST_OK);
}

static void prepare(const uint8_t *data) {
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    memcpy(&state, data + 24, sizeof state);
    require(calendar_ask_bench_reset());
    for (uint8_t record = 0; record < stored; record++) {
        uint64_t choice = pick_of(&state, 5);
        if (choice < 2u) fold_brand(&state);
        else if (choice < 4u) fold_series(&state);
        else fold_other(&state);
    }
    if ((data[14] & 7u) == 0u) stage_extremes(&state);
}

static bool through_kit(const call_request *call, const sending *send, delivered *seen) {
    evtest_rc sent = calendar_ask_bench_send(call, send->tail, send->tail_bytes, (send->flags & 2u) != 0u);
    if (sent != EVTEST_OK) return false;
    seen->count = calendar_ask_bench_outputs();
    seen->kind = calendar_ask_bench_output_kind(0);
    if (seen->count > 0u) require(calendar_ask_bench_output_payload(0, &seen->payload, &seen->bytes));
    return true;
}

static void directly(const call_request *call, const sending *send, delivered *seen) {
    ask_bench_scene scene = {.tail = send->tail, .tail_bytes = send->tail_bytes,
                             .scratch_bytes = sizeof(calendar_ask_scratch), .calendar = ask_bench_calendar()};
    direct_book.without_state = false;
    calendar_ask_bench_direct(&scene, call, &direct_book);
    require(direct_book.commits == direct_book.reserves);
    seen->count = direct_book.commits;
    seen->kind = direct_book.reserved_kind;
    seen->payload = direct_book.bytes;
    seen->bytes = direct_book.reserved_bytes;
}

static bool deliver(const call_request *call, const sending *send, delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if ((send->flags & 0x30u) == 0u) return through_kit(call, send, seen);
    directly(call, send, seen);
    return true;
}

static bool outcome_fits_tool(const calendar_answered *answered, uint16_t tool) {
    bool range = answered->outcome == CALENDAR_OUTCOME_FOUND_RANGE && tool == CALENDAR_ASK_FIND;
    return answered->outcome == tool + 1u || range;
}

static void check_read(const calendar_answered *answered, uint16_t tool) {
    require(answered->text_bytes == 0u && outcome_fits_tool(answered, tool));
    if (answered->outcome == CALENDAR_OUTCOME_FOUND) require(answered->first_night == answered->last_night);
    if (answered->outcome == CALENDAR_OUTCOME_UPCOMING) require(answered->limit >= 1u && answered->limit <= 50u);
    if (answered->outcome != CALENDAR_OUTCOME_UPCOMING) require(answered->limit == 0u);
    require(answered->brand <= VENUE_CALENDAR_BRANDS_CAP && answered->series_given <= 1u && answered->offset >= 0);
    require(answered->first_night >= 0 && answered->first_night <= answered->last_night);
    require(answered->last_night - answered->first_night < CALENDAR_ASK_NIGHTS_MAX);
}

static void check_answered(const call_request *call, const delivered *seen) {
    calendar_answered answered;
    const unsigned char *text = seen->payload + sizeof answered;
    require(seen->count == 1u && seen->kind == CALENDAR_ANSWERED && seen->bytes >= sizeof answered);
    memcpy(&answered, seen->payload, sizeof answered);
    require(memcmp(&answered.call, call, sizeof *call) == 0);
    require(answered.text_bytes == seen->bytes - sizeof answered && answered.reserved[0] == 0u);
    if (answered.outcome == CALENDAR_OUTCOME_BROKEN) {
        require(answered.text_bytes == strlen(internal_failure) && memcmp(text, internal_failure, answered.text_bytes) == 0);
    } else if (answered.outcome == CALENDAR_OUTCOME_BAD_ARGUMENTS) {
        require(answered.text_bytes > 0u && memchr(text, '\n', answered.text_bytes) == NULL);
    } else {
        check_read(&answered, call->ticket.tool);
    }
}

static void run_structured(const uint8_t *data) {
    model_call call;
    call_request prefix;
    delivered seen;
    sending send = {.tail = (const unsigned char *)json, .flags = data[0]};
    calendar_ask_model_choose(&call, data[1], data + 2);
    send.tail_bytes = calendar_ask_model_json(&call, json, sizeof json);
    prefix = calendar_ask_bench_call(call.tool, send.tail_bytes);
    require(deliver(&prefix, &send, &seen));
    check_answered(&prefix, &seen);
    calendar_ask_model_expect_of(&call, &prefix, ask_bench_calendar(), &want);
    require(seen.bytes == want.bytes && memcmp(seen.payload, want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static void run_raw(const uint8_t *data, size_t size) {
    delivered seen;
    sending send = {.tail = data + HEADER_BYTES, .flags = data[0]};
    call_request call;
    send.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
    call = calendar_ask_bench_call((uint16_t)(data[1] % 4u), send.tail_bytes);
    if ((data[0] & 4u) != 0u) memcpy(&call, data + 16, 16);
    if ((data[0] & 8u) != 0u) call.args_bytes = (uint32_t)(data[2] | (data[3] << 8));
    if (!deliver(&call, &send, &seen)) return;
    if (!envelope_holds(&call)) {
        require(seen.count == 0u);
        return;
    }
    check_answered(&call, &seen);
    if (call.ticket.tool >= CALENDAR_TOOLS || call.args_bytes != send.tail_bytes) {
        require(seen.kind == CALENDAR_ANSWERED && seen.payload[69] == CALENDAR_OUTCOME_BROKEN);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    prepare(data);
    if ((data[0] & 1u) != 0u) run_structured(data);
    else run_raw(data, size);
    return 0;
}
