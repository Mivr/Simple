#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_bench.h"
#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 700, STORED_MAX = 12, EXTRA_EVENTS = 6, EXTRA_SLOT = 16, EVENT_CHOICES = 5 };

static const int64_t extremes[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, INT64_MAX - 1, INT64_MAX,
                                   (int64_t)ASK_BENCH_OPENING - 500 * (int64_t)ASK_BENCH_DAY,
                                   (int64_t)ASK_BENCH_OPENING + 500 * (int64_t)ASK_BENCH_DAY};

static const uint16_t arrivals[] = {0, 1439, 1440, 1799, 5999, 65535};
static const uint32_t changes[] = {0, 1, 2, 255, 256, UINT32_MAX};
static const unsigned events[EVENT_CHOICES] = {0x5f, 0x60, 0x63, 0x71, 0xa0};
static const char internal_failure[] = "the reservations are not available";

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
static resv_state built;
static uint64_t sequence;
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

static void fold_direct(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    const ev_selector *selector = &resv_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = ++sequence, .time_us = time_us};
    for (size_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&built.book, &head, payload);
    }
}

static void fold_seed_record(void) {
    reservations_core core;
    memset(&core, 0, sizeof core);
    ask_bench_resv_id(core.reservation, 1);
    ask_bench_event_id(core.event, ASK_BENCH_WINTER);
    memcpy(core.table, "booth-1", 7);
    core.arrival_min = 1290;
    core.party = 4;
    core.status = RESERVATIONS_STATUS_ACTIVE;
    memcpy(core.lang, "en", 2);
    fold_direct(RESERVATIONS_SET, &core, sizeof core, 1000);
}

static void fold_set(uint64_t *state) {
    reservations_core core;
    memset(&core, 0, sizeof core);
    ask_bench_resv_id(core.reservation, (unsigned)(0x20u + pick_of(state, 64)));
    ask_bench_event_id(core.event, events[pick_of(state, EVENT_CHOICES)]);
    core.table[0] = (char)next_random(state);
    core.created_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
    core.updated_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
    core.arrival_min = arrivals[pick_of(state, sizeof arrivals / sizeof arrivals[0])];
    core.party = (uint8_t)next_random(state);
    core.status = (uint8_t)pick_of(state, 5);
    core.texts = (uint8_t)next_random(state);
    fold_direct(RESERVATIONS_SET, &core, sizeof core, (int64_t)next_random(state));
}

static void fold_requested(uint64_t *state) {
    reservations_requested requested;
    memset(&requested, 0, sizeof requested);
    ask_bench_resv_id(requested.resv, (unsigned)(pick_of(state, 4) == 0 ? 1u : 0x20u + pick_of(state, 64)));
    ask_bench_event_id(requested.event, events[pick_of(state, EVENT_CHOICES)]);
    requested.change = changes[pick_of(state, sizeof changes / sizeof changes[0])];
    requested.kind = (uint8_t)pick_of(state, 6);
    requested.fields = (uint8_t)next_random(state);
    requested.party = (uint8_t)next_random(state);
    requested.arrival_min = arrivals[pick_of(state, sizeof arrivals / sizeof arrivals[0])];
    requested.texts = (uint8_t)next_random(state);
    fold_direct(RESERVATIONS_REQUESTED, &requested, sizeof requested, (int64_t)next_random(state));
}

static int64_t end_after(int64_t start, uint64_t choice) {
    if (choice == 0u || start > INT64_MAX - ASK_BENCH_HOUR) return start;
    return start + ASK_BENCH_HOUR;
}

static void stage_extra(uint64_t *state, size_t index) {
    venue_calendar_entry *entry = &ask_bench_staged_calendar()->events[EXTRA_SLOT + index];
    memset(entry, 0, sizeof *entry);
    entry->used = (uint8_t)(pick_of(state, 3) == 0 ? 0 : next_random(state) | 1u);
    ask_bench_event_id(entry->core.event_id, (unsigned)(0xa0u + index));
    entry->core.brand = (uint8_t)(pick_of(state, 3) == 0 ? 0 : next_random(state) | 1u);
    entry->core.start_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
    entry->core.end_utc = end_after(entry->core.start_utc, pick_of(state, 2));
}

static void stage_calendar(uint64_t *state) {
    static const uint32_t counts[] = {0, 5, 512, UINT32_MAX};
    ask_bench_event(ASK_BENCH_WINTER, ASK_BENCH_OPENING, ASK_BENCH_OPENING + 6 * ASK_BENCH_HOUR);
    ask_bench_event(ASK_BENCH_AFTER, ASK_BENCH_LATE, ASK_BENCH_LATE + 2 * ASK_BENCH_HOUR);
    ask_bench_event(ASK_BENCH_GONE, ASK_BENCH_PAST, ASK_BENCH_PAST + 4 * ASK_BENCH_HOUR);
    ask_bench_draft(ASK_BENCH_DRAFT);
    ask_bench_event(ASK_BENCH_QUIET, ASK_BENCH_OPENING + 7 * ASK_BENCH_DAY, ASK_BENCH_OPENING + 8 * ASK_BENCH_DAY);
    for (size_t index = 0; index < EXTRA_EVENTS; index++) stage_extra(state, index);
    ask_bench_staged_calendar()->n_events = counts[pick_of(state, 4)];
    require(ask_bench_publish_calendar() == EVTEST_OK);
}

static uint64_t seed_of(const uint8_t *data) {
    uint64_t seed = 0;
    memcpy(&seed, data + 24, sizeof seed);
    return seed;
}

static void prepare(const uint8_t *data) {
    uint64_t state = seed_of(data);
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    require(reserve_ask_bench_reset());
    memset(&built, 0, sizeof built);
    fold_seed_record();
    for (uint8_t record = 0; record < stored; record++) {
        if ((next_random(&state) & 1u) == 0u) fold_set(&state);
        else fold_requested(&state);
    }
    require(evtest_kit_preset(ask_bench_kit(), "reservations.book", &built.book, sizeof built.book) == EVTEST_OK);
    stage_calendar(&state);
}

static const void *state_of(const char *selector, uint32_t bytes) {
    uint32_t held = 0;
    const void *found = evtest_state(&ask_bench_kit()->bench, selector, &held);
    require(found != NULL && held == bytes);
    return found;
}

static uint64_t count_event(unsigned event, bool with_cancelled) {
    resv_filter filter = {.with_cancelled = with_cancelled};
    ask_bench_event_id(filter.event, event);
    return resv_list_event(state_of("reservations.book", sizeof(resv_book)), &filter, NULL, 0);
}

static bool exists(const uint8_t *identity) {
    resv_view_row row;
    return resv_view(state_of("reservations.book", sizeof(resv_book)), identity, &row);
}

static bool known_event(const uint8_t *identity) {
    const venue_calendar_entry *entry =
        venue_calendar_event(state_of("venue.calendar", sizeof(venue_calendar_calendar)), identity);
    return entry != NULL && entry->core.brand != 0u;
}

static bool text_has_newline(const unsigned char *text, uint32_t bytes) {
    return memchr(text, '\n', bytes) != NULL;
}

static void check_refused(const call_request *call, const reservations_answered *answered, const unsigned char *text) {
    if (answered->reason == 0u) {
        require(answered->text_bytes == strlen(internal_failure));
        require(memcmp(text, internal_failure, answered->text_bytes) == 0);
        return;
    }
    require(answered->reason == RESERVATIONS_REJECT_BAD_PARTY || answered->reason == RESERVATIONS_REJECT_BAD_ARRIVAL);
    require(answered->text_bytes == 0u);
    require(call->ticket.tool == RESERVATIONS_TOOL_UPDATE || call->ticket.tool == RESERVATIONS_TOOL_BOOK);
}

static void check_answered(const call_request *call, const unsigned char *payload, uint32_t bytes) {
    reservations_answered answered;
    const unsigned char *text = payload + sizeof answered;
    uint32_t text_bytes = bytes - (uint32_t)sizeof answered;
    require(bytes >= sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    require(answered.text_bytes == text_bytes);
    require(text_bytes <= RESERVATIONS_ANSWERED_TEXT_MAX);
    if (answered.outcome == RESERVATIONS_OUTCOME_BAD_ARGUMENTS) require(text_bytes > 0u);
    if (answered.outcome == RESERVATIONS_OUTCOME_BAD_ARGUMENTS) require(!text_has_newline(text, text_bytes));
    if (answered.outcome == RESERVATIONS_OUTCOME_READ) require(text_bytes == 0u);
    if (answered.outcome == RESERVATIONS_OUTCOME_READ) require(call->ticket.tool <= RESERVATIONS_TOOL_GET);
    if (answered.outcome == RESERVATIONS_OUTCOME_REFUSED) check_refused(call, &answered, text);
    require(answered.outcome >= RESERVATIONS_OUTCOME_READ && answered.outcome <= RESERVATIONS_OUTCOME_BAD_ARGUMENTS);
}

static void check_book(const unsigned char *payload, uint32_t bytes) {
    reservations_book request;
    require(bytes >= sizeof request);
    memcpy(&request, payload, sizeof request);
    require(request.party >= RESERVATIONS_PARTY_MIN && request.party <= RESERVATIONS_PARTY_MAX);
    require(request.arrival_min <= RESERVATIONS_ARRIVAL_LOCAL_MAX && known_event(request.event));
    require(request.name_bytes >= 1u && request.name_bytes <= RESERVATIONS_NAME_MAX);
    require(request.lang[0] >= 'a' && request.lang[0] <= 'z' && request.lang[1] >= 'a' && request.lang[1] <= 'z');
    require(bytes - sizeof request ==
            (uint32_t)request.name_bytes + request.phone_bytes + request.email_bytes + request.notes_bytes);
}

static void check_update(const unsigned char *payload, uint32_t bytes) {
    reservations_update request;
    require(bytes >= sizeof request);
    memcpy(&request, payload, sizeof request);
    require(request.fields >= 1u && request.fields <= RESERVATIONS_UPDATE_FIELDS_ALL && exists(request.reservation));
    if ((request.fields & RESERVATIONS_CHANGE_PARTY) != 0u) require(request.party >= 2u && request.party <= 6u);
    if ((request.fields & RESERVATIONS_CHANGE_ARRIVAL) != 0u) require(request.arrival_min <= 1439u);
    require(bytes - sizeof request == request.notes_bytes && request.notes_bytes <= RESERVATIONS_NOTES_MAX);
}

static void check_cancel(const unsigned char *payload, uint32_t bytes) {
    reservations_cancel request;
    require(bytes >= sizeof request);
    memcpy(&request, payload, sizeof request);
    require(exists(request.reservation) && bytes - sizeof request == request.reason_bytes);
    require(request.reason_bytes >= 1u && request.reason_bytes <= RESERVATIONS_REASON_MAX);
}

static void check_request(const call_request *call, uint16_t kind, const unsigned char *payload, uint32_t bytes) {
    if (kind == RESERVATIONS_ANSWERED) check_answered(call, payload, bytes);
    if (kind == RESERVATIONS_BOOK) check_book(payload, bytes);
    if (kind == RESERVATIONS_UPDATE) check_update(payload, bytes);
    if (kind == RESERVATIONS_CANCEL) check_cancel(payload, bytes);
    if (kind == RESERVATIONS_REINSTATE) require(bytes == RESERVATIONS_REINSTATE_BYTES && exists(payload + sizeof *call));
}

static bool through_kit(const call_request *call, const sending *send, delivered *seen) {
    evtest_rc sent = reserve_ask_bench_send(call, send->tail, send->tail_bytes, (send->flags & 2u) != 0u);
    if (sent != EVTEST_OK) return false;
    seen->count = ask_bench_outputs();
    seen->kind = ask_bench_output_kind(0);
    if (seen->count > 0u) require(ask_bench_output_payload(0, &seen->payload, &seen->bytes));
    return true;
}

static void directly(const call_request *call, const sending *send, delivered *seen) {
    ask_bench_scene scene = {.tail = send->tail, .tail_bytes = send->tail_bytes,
                             .scratch_bytes = sizeof(reservations_ask_scratch),
                             .book = state_of("reservations.book", sizeof(resv_book)),
                             .calendar = state_of("venue.calendar", sizeof(venue_calendar_calendar))};
    direct_book.without_state = false;
    reserve_ask_bench_direct(&scene, call, &direct_book);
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

static void check_output(const call_request *call, const delivered *seen) {
    require(seen->count == 1u);
    require(seen->bytes >= sizeof *call && memcmp(seen->payload, call, sizeof *call) == 0);
    require(seen->kind == RESERVATIONS_ANSWERED || (seen->kind >= RESERVATIONS_BOOK && seen->kind <= RESERVATIONS_REINSTATE));
    check_request(call, seen->kind, seen->payload, seen->bytes);
}

static void run_structured(const uint8_t *data) {
    model_call call;
    call_request prefix;
    delivered seen;
    sending send = {.tail = (const unsigned char *)json, .flags = data[0]};
    reserve_ask_model_choose(&call, data[1], data + 2, data[12]);
    send.tail_bytes = reserve_ask_model_json(&call, json, sizeof json);
    prefix = reserve_ask_bench_call(call.tool, send.tail_bytes);
    require(deliver(&prefix, &send, &seen));
    check_output(&prefix, &seen);
    memset(&want, 0, sizeof want);
    reserve_ask_model_expect_of(&call, &prefix, count_event, &want);
    require(seen.kind == want.kind && seen.bytes == want.bytes);
    require(memcmp(seen.payload, want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call, uint32_t tail_bytes) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes != tail_bytes) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static void run_raw(const uint8_t *data, size_t size) {
    delivered seen;
    sending send = {.tail = data + HEADER_BYTES, .flags = data[0]};
    call_request call;
    send.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
    call = reserve_ask_bench_call((uint16_t)(data[1] % 8u), send.tail_bytes);
    if ((data[0] & 4u) != 0u) memcpy(&call, data + 16, 16);
    if ((data[0] & 8u) != 0u) call.ticket.tool = (uint16_t)(data[2] | (data[3] << 8));
    if (!deliver(&call, &send, &seen)) return;
    if (!envelope_holds(&call, send.tail_bytes)) {
        require(seen.count == 0u);
        return;
    }
    check_output(&call, &seen);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    prepare(data);
    if ((data[0] & 1u) != 0u) run_structured(data);
    else run_raw(data, size);
    return 0;
}
