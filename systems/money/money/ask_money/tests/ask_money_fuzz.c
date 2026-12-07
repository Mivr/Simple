#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"
#include "systems/money/money/ask_money/tests/ask_money_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 700, STORED_MAX = 12, NAME_BYTES = 96, NAME_MOST = 56 };

static const int64_t extremes[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, INT64_MAX - 1, INT64_MAX};
static const char internal_failure[] = "the money data is not available.";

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
static bench_book direct_book;
static money_venue_venue staged;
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

static void event_id_of(uint8_t identity[16], uint64_t *state) {
    model_event_id(identity, (unsigned)(1u + pick_of(state, MODEL_EVENTS)));
    if (pick_of(state, 8) == 0) identity[(size_t)pick_of(state, 16)] = (uint8_t)next_random(state);
}

static void fold_event(uint64_t *state) {
    calendar_event_set core;
    memset(&core, 0, sizeof core);
    event_id_of(core.event_id, state);
    core.start_utc = model_times[pick_of(state, MODEL_TIMES)];
    core.end_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
    core.brand = (uint8_t)(pick_of(state, 3) == 0 ? next_random(state) : pick_of(state, 3));
    core.status = (uint8_t)next_random(state);
    core.flags = (uint8_t)next_random(state);
    require(ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core, true) == EVTEST_OK);
}

static void fold_named(uint64_t *state) {
    unsigned char buffer[NAME_BYTES] = {0};
    calendar_put_name head = {.text_bytes = (uint16_t)pick_of(state, NAME_MOST + 1u)};
    event_id_of(head.event_id, state);
    memcpy(buffer, &head, sizeof head);
    memset(buffer + sizeof head, 'n', NAME_BYTES - sizeof head);
    require(ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, buffer, (uint32_t)(sizeof head + head.text_bytes), true) ==
            EVTEST_OK);
}

static void fold_gone(uint64_t *state) {
    calendar_drop_event gone;
    calendar_put_event_series link;
    memset(&link, 0, sizeof link);
    if (pick_of(state, 2) == 0) {
        event_id_of(gone.event_id, state);
        require(ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &gone, sizeof gone, true) == EVTEST_OK);
        return;
    }
    event_id_of(link.event_id, state);
    link.series_id[(size_t)pick_of(state, 16)] = (uint8_t)next_random(state);
    require(ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, true) == EVTEST_OK);
}

static void stage_extremes(uint64_t *state) {
    memcpy(&staged, ask_money_bench_venue(), sizeof staged);
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index += 1u + pick_of(state, 64)) {
        money_venue_event *entry = &staged.calendar.events[index];
        entry->used = (uint8_t)next_random(state);
        entry->core.brand = (uint8_t)next_random(state);
        entry->core.start_utc = model_times[pick_of(state, MODEL_TIMES)];
        event_id_of(entry->core.event_id, state);
    }
    staged.calendar.n_events = (uint32_t)next_random(state);
    staged.calendar.n_rejected = (uint32_t)next_random(state);
    require(evtest_kit_preset(ask_money_bench_kit(), "money.venue", &staged, sizeof staged) == EVTEST_OK);
}

static void prepare(const uint8_t *data) {
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    memcpy(&state, data + 24, sizeof state);
    require(ask_money_bench_reset());
    for (uint8_t record = 0; record < stored; record++) {
        uint64_t choice = pick_of(&state, 6);
        if (choice < 3u) fold_event(&state);
        else if (choice < 5u) fold_named(&state);
        else fold_gone(&state);
    }
    if ((data[14] & 7u) == 0u) stage_extremes(&state);
}

static bool through_kit(const call_request *call, const sending *send, delivered *seen) {
    evtest_rc sent = ask_money_bench_send(call, send->tail, send->tail_bytes, (send->flags & 2u) != 0u);
    if (sent != EVTEST_OK) return false;
    seen->count = ask_money_bench_outputs();
    seen->kind = ask_money_bench_output_kind(0);
    if (seen->count > 0u) require(bench_output_payload(0, &seen->payload, &seen->bytes));
    return true;
}

static bool small_scratch(uint8_t flags) {
    return (flags & 0x30u) != 0u && (flags & 0xC0u) == 0x40u;
}

static void directly(const call_request *call, const sending *send, delivered *seen) {
    bench_scene scene = {.tail = send->tail, .tail_bytes = send->tail_bytes, .scratch_bytes = sizeof(ask_money_scratch),
                         .venue = ask_money_bench_venue()};
    if (small_scratch(send->flags)) scene.scratch_bytes--;
    direct_book.without_state = false;
    ask_money_bench_direct(&scene, call, &direct_book);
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

static void check_answered(const call_request *call, const delivered *seen) {
    money_answered_money answered;
    const unsigned char *text = seen->payload + sizeof answered;
    require(seen->count == 1u && seen->kind == MONEY_ANSWERED_MONEY && seen->bytes >= sizeof answered);
    memcpy(&answered, seen->payload, sizeof answered);
    require(memcmp(&answered.call, call, sizeof *call) == 0);
    require(answered.text_bytes == seen->bytes - sizeof answered);
    require(answered.reserved[0] == 0u && answered.reserved[3] == 0u && answered.replaced == 0u);
    if (answered.outcome == MONEY_OUTCOME_BROKEN) {
        require(answered.text_bytes == strlen(internal_failure));
        require(memcmp(text, internal_failure, answered.text_bytes) == 0);
    } else {
        require(answered.outcome == MONEY_OUTCOME_BAD_ARGUMENTS || answered.outcome == MONEY_OUTCOME_READ);
        require((answered.outcome == MONEY_OUTCOME_READ) == (answered.text_bytes == 0u));
    }
}

static void run_structured(const uint8_t *data) {
    model_call call;
    call_request prefix;
    delivered seen;
    sending send = {.tail = (const unsigned char *)json, .flags = data[0]};
    bool shortened = (data[0] & 0xC0u) == 0xC0u && (data[0] & 0x30u) != 0u;
    ask_money_model_choose(&call, data[1], data + 2);
    send.tail_bytes = ask_money_model_json(&call, json, sizeof json);
    prefix = ask_money_bench_call(call.tool, shortened ? send.tail_bytes - 1u : send.tail_bytes);
    require(deliver(&prefix, &send, &seen));
    require(seen.count == 1u);
    if (shortened || small_scratch(send.flags)) {
        require(seen.payload[offsetof(money_answered_money, outcome)] == MONEY_OUTCOME_BROKEN);
        check_answered(&prefix, &seen);
        return;
    }
    ask_money_model_expect_of(&call, &prefix, ask_money_bench_venue(), &want);
    require(seen.kind == want.kind && seen.bytes == want.bytes && memcmp(seen.payload, want.payload, want.bytes) == 0);
    if (want.kind == MONEY_ANSWERED_MONEY) check_answered(&prefix, &seen);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static void check_raw(const call_request *call, const sending *send, const delivered *seen) {
    bool cash = call->ticket.tool >= MONEY_TOOLS_OF_MONEY && call->ticket.tool < MONEY_TOOLS;
    if (!envelope_holds(call) || cash) {
        require(seen->count == 0u);
        return;
    }
    if (seen->kind == MONEY_FORECAST_PUT) {
        require(seen->count == 1u && seen->bytes == MONEY_FORECAST_PUT_BYTES && call->ticket.tool == 2u);
        require(memcmp(seen->payload, call, sizeof *call) == 0);
        return;
    }
    check_answered(call, seen);
    if (call->ticket.tool >= MONEY_TOOLS_OF_MONEY || call->args_bytes != send->tail_bytes || small_scratch(send->flags)) {
        require(seen->payload[offsetof(money_answered_money, outcome)] == MONEY_OUTCOME_BROKEN);
    }
}

static void scramble(call_request *call, const uint8_t *bytes) {
    call->ticket.tool = (uint16_t)(bytes[0] % 4u == 0u ? (unsigned)(bytes[1] | (bytes[2] << 8)) : bytes[1] % 170u);
    call->ticket.caller = (uint8_t)(bytes[3] % 5u);
    call->ticket.reserved = (uint8_t)(bytes[4] % 4u == 0u ? bytes[5] : 0u);
    call->address.system = (uint16_t)(bytes[6] % 18u);
    call->address.slot = (uint16_t)(bytes[7] % 7u);
}

static void run_raw(const uint8_t *data, size_t size) {
    delivered seen;
    sending send = {.tail = data + HEADER_BYTES, .flags = data[0]};
    call_request call;
    send.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
    call = ask_money_bench_call((uint16_t)(data[1] % 12u), send.tail_bytes);
    if ((data[0] & 4u) != 0u) scramble(&call, data + 16);
    if ((data[0] & 8u) != 0u) call.args_bytes = (uint32_t)(data[2] | (data[3] << 8));
    if (!deliver(&call, &send, &seen)) return;
    check_raw(&call, &send, &seen);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    prepare(data);
    if ((data[0] & 1u) != 0u) run_structured(data);
    else run_raw(data, size);
    return 0;
}
