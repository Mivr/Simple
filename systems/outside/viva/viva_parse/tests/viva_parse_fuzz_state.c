#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz.h"

enum { CONTINUATION_TURNS = 8, SEED_ARG_BYTES = 2, STORED_MAX = 12, FINALS = 4, PAYLOAD_BYTES = 192, SMALL_SEQ = 8, SMALL_ROWS = 3, MICROS = 1000000 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t offset;
} fuzz_reader;

static const uint16_t operations[] = {0, 1, 2, 3, 4, 5, 4, 1, 6, UINT16_MAX};
static const uint16_t statuses[] = {200, 200, 200, 429, 401, 403, 500, 204, 0, 400};
static viva_parse_walk state;
static viva_parse_walk model;
static _Alignas(8) unsigned char payload[PAYLOAD_BYTES];
static _Alignas(8) unsigned char final_bytes[OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX];
static unsigned char shared_hash[VIVA_HASH_BYTES];
static model_page small_page;
static core_str_t small_body;
static uint64_t next_seq;

static void take(fuzz_reader *reader, void *into, size_t length) {
    size_t left = reader->size - reader->offset;
    size_t taken = left < length ? left : length;
    memset(into, 0, length);
    if (taken > 0) memcpy(into, reader->data + reader->offset, taken);
    reader->offset += taken;
}

static uint8_t take_byte(fuzz_reader *reader) {
    uint8_t value;
    take(reader, &value, sizeof value);
    return value;
}

static uint16_t take_operation(fuzz_reader *reader) {
    return operations[take_byte(reader) % (sizeof operations / sizeof operations[0])];
}

static uint64_t take_seq(fuzz_reader *reader) {
    uint8_t mode = take_byte(reader);
    uint64_t raw;
    if ((mode & 3u) == 3u) {
        take(reader, &raw, sizeof raw);
        return raw;
    }
    return (mode & 3u) == 2u ? UINT64_MAX - (mode >> 2) : (uint64_t)(mode >> 2) % SMALL_SEQ;
}

static void seed_calls(fuzz_reader *reader) {
    for (uint32_t slot = 0; slot < VIVA_PARSE_CALLS; slot++) {
        viva_parse_book *book = &state.calls[slot];
        uint8_t flags = take_byte(reader);
        book->go_seq = take_seq(reader);
        book->operation = take_operation(reader);
        book->answered = (uint8_t)(flags & 1u);
        book->call = (flags & 2u) != 0 ? BENCH_CALL : flags;
        take(reader, book->arg, SEED_ARG_BYTES);
    }
    state.active = (take_byte(reader) & 1u) != 0 ? state.calls[0].go_seq : take_seq(reader);
    state.step_first = take_seq(reader);
}

static void seed_next(fuzz_reader *reader) {
    viva_parse_next *next = &state.next;
    uint8_t flags = take_byte(reader);
    state.walking = (uint8_t)(flags & 1u);
    state.slices = (flags & 0x20u) != 0 ? take_byte(reader) : (uint8_t)(flags >> 6);
    next->go_seq = (flags & 2u) != 0 ? state.active : take_seq(reader);
    next->operation = take_operation(reader);
    next->phase = (uint8_t)((flags >> 2) & 1u);
    take(reader, &next->offset, 2);
    take(reader, &next->rows, 2);
    if ((flags & 0x10u) != 0) memcpy(next->hash, shared_hash, sizeof next->hash);
    memcpy(next->arg, state.calls[0].arg, sizeof next->arg);
}

static void seed_range(fuzz_reader *reader, viva_parse_range *range) {
    uint8_t flags = take_byte(reader);
    range->held = (uint8_t)(flags & 1u);
    range->answered = (uint8_t)((flags >> 1) & 1u);
    range->first_seq = take_seq(reader);
    range->last_seq = take_seq(reader);
    range->operation = take_operation(reader);
    take(reader, range->arg, SEED_ARG_BYTES);
}

static void seed(fuzz_reader *reader) {
    memset(&state, 0, sizeof state);
    memset(shared_hash, 0x5A, sizeof shared_hash);
    seed_calls(reader);
    seed_next(reader);
    seed_range(reader, &state.current);
    seed_range(reader, &state.ended);
    model = state;
}

static void widen(fuzz_reader *reader, unsigned char *bytes, uint32_t length) {
    static const int64_t wide[] = {INT64_MIN, INT64_MAX, 0, -1};
    uint8_t mask = take_byte(reader), choices = take_byte(reader);
    for (uint32_t word = 0; word < 4; word++) {
        int64_t value = wide[(choices >> (2u * word)) & 3u];
        uint32_t place = 8u * word;
        if (((mask >> word) & 1u) != 0 && place + sizeof value <= length) memcpy(bytes + place, &value, sizeof value);
    }
}

static void tie_go_seq(fuzz_reader *reader, unsigned char *bytes) {
    uint8_t pick = take_byte(reader);
    uint64_t seq = (pick & 4u) != 0 ? state.active : state.calls[pick % VIVA_PARSE_CALLS].go_seq;
    if ((pick & 8u) != 0) memcpy(bytes, &seq, sizeof seq);
}

static void spoil_next(viva_parse_next *next, uint8_t pick) {
    uint32_t most = next->operation == VIVA_OP_BENEFICIARIES ? VIVA_PARSE_PAYEES_MAX : VIVA_PARSE_ROWS_MAX;
    static const uint32_t offsets[] = {0, 1, OUTCALL_ANSWER_MAX, OUTCALL_ANSWER_MAX + 1u};
    uint32_t edge = (pick >> 3) & 3u;
    uint32_t rows = edge == 3u ? UINT32_MAX : most + (edge == 2u ? most : edge);
    if ((pick & 7u) == 1u) next->arg[pick % VIVA_ARG_BYTES] ^= 1u;
    if ((pick & 7u) == 2u) next->operation = (uint16_t)(next->operation % VIVA_OP_TOKEN + 1u);
    if ((pick & 7u) == 3u) next->phase ^= 1u;
    if ((pick & 7u) == 4u) next->offset = offsets[edge];
    if ((pick & 7u) == 5u) next->rows = rows;
    if ((pick & 7u) == 6u) next->call ^= 1u;
}

static void shape_next(fuzz_reader *reader, unsigned char *bytes) {
    viva_parse_next next;
    const viva_parse_book *book = NULL;
    uint8_t pick = take_byte(reader);
    memcpy(&next, bytes, sizeof next);
    for (uint32_t slot = 0; slot < VIVA_PARSE_CALLS; slot++) {
        if (next.go_seq != 0 && state.calls[slot].go_seq == next.go_seq) book = &state.calls[slot];
    }
    if (book == NULL || (pick & 0x80u) != 0) return;
    next.call = book->call;
    next.operation = book->operation;
    next.phase = book->operation == VIVA_OP_BENEFICIARIES ? 1u : 0u;
    next.offset = 1u + (uint32_t)take_byte(reader);
    next.rows = (uint32_t)take_byte(reader) % 130u;
    memcpy(next.arg, book->arg, sizeof next.arg);
    spoil_next(&next, pick);
    memcpy(bytes, &next, sizeof next);
}

static void fold_stored(fuzz_reader *reader) {
    const ev_selector *selector = &viva_parse_module.selectors[0];
    const ev_fold *row = &selector->folds[take_byte(reader) % selector->fold_count];
    ev_head head = {.len = row->least, .kind = row->kind, .seq = ++next_seq};
    if (row->kind == VIVA_PARSE_NEXT && (take_byte(reader) & 1u) != 0) {
        memset(payload, 0, row->least);
        memcpy(payload, &state.active, sizeof state.active);
    } else {
        take(reader, payload, row->least);
        widen(reader, payload, row->least);
        if (row->kind != VIVA_OUTCALL_GO && row->kind != EV_KIND_STARTED) tie_go_seq(reader, payload);
    }
    if (row->kind == VIVA_PARSE_NEXT) shape_next(reader, payload);
    row->fold(&state, &head, payload);
    viva_parse_model_fold(&model, row->kind, payload, head.seq);
    viva_parse_fuzz_require(memcmp(&state, &model, sizeof state) == 0);
}

static uint32_t answered_body(fuzz_reader *reader, outcall_answered *answered) {
    uint8_t flags = take_byte(reader);
    answered->outcome = (uint8_t)((flags & 7u) == 7u ? take_byte(reader) % 10u : 0u);
    answered->status = statuses[take_byte(reader) % (sizeof statuses / sizeof statuses[0])];
    answered->in_blob = (uint8_t)((flags >> 3) & 1u);
    answered->exchanged = (uint8_t)((flags >> 4) & 1u);
    answered->plain_count = (uint8_t)((flags >> 5) & 1u);
    answered->plain_state[0] = (uint8_t)((flags >> 6) & 1u);
    memset(answered->reserved, 0, sizeof answered->reserved);
    if ((flags & 0x80u) == 0) memcpy(answered->blob_hash, shared_hash, sizeof answered->blob_hash);
    answered->body_bytes = answered->in_blob != 0 ? 0u : (uint32_t)small_body.len;
    return answered->body_bytes;
}

static uint32_t final_answer(fuzz_reader *reader) {
    static outcall_answered answered;
    uint32_t tail;
    take(reader, &answered, sizeof answered);
    tie_go_seq(reader, (unsigned char *)&answered);
    answered.plain_bytes_1 = answered.plain_bytes_2 = answered.plain_bytes_3 = answered.plain_bytes_4 = 0;
    memset(answered.plain_state, 0, sizeof answered.plain_state);
    tail = answered_body(reader, &answered);
    memcpy(final_bytes, &answered, sizeof answered);
    if (tail > 0) memcpy(final_bytes + sizeof answered, small_body.ptr, tail);
    return (uint32_t)sizeof answered + tail;
}

static uint32_t final_slice(fuzz_reader *reader) {
    static viva_parse_slice slice;
    uint8_t flags = take_byte(reader);
    memset(&slice, 0, sizeof slice);
    slice.go_seq = state.next.go_seq;
    slice.offset = state.next.offset;
    slice.rows = state.next.rows;
    slice.phase = state.next.phase;
    memcpy(slice.hash, state.next.hash, sizeof slice.hash);
    if ((flags & 1u) != 0) take(reader, &slice.offset, 2);
    if ((flags & 2u) != 0) slice.go_seq = take_seq(reader);
    memcpy(final_bytes, &slice, sizeof slice);
    return sizeof slice;
}

static uint32_t final_refusal(fuzz_reader *reader) {
    static ev_step_refused refused;
    uint8_t flags;
    take(reader, &refused, sizeof refused);
    flags = take_byte(reader);
    refused.origin_seq = (flags & 1u) != 0 ? state.current.first_seq : state.ended.last_seq;
    if ((flags & 2u) != 0) refused.origin_seq += (flags & 4u) != 0 ? 1u : UINT64_MAX;
    if ((flags & 8u) == 0) refused.origin_system = BENCH_SYSTEM;
    memcpy(final_bytes, &refused, sizeof refused);
    return sizeof refused;
}

static const uint16_t final_kinds[FINALS] = {VIVA_OUTCALL_ANSWERED, VIVA_CLOCK_TICK, VIVA_PARSE_SLICE,
                                             EV_KIND_STEP_REFUSED};

static uint32_t final_event(fuzz_reader *reader, uint32_t final) {
    if (final == 0) return final_answer(reader);
    if (final == 2) return final_slice(reader);
    if (final == 3) return final_refusal(reader);
    memset(final_bytes, 0, sizeof(clock_tick));
    return sizeof(clock_tick);
}

static uint16_t output_kind(uint32_t index) {
    ev_head head = {0};
    const unsigned char *bytes = NULL;
    viva_parse_fuzz_require(evtest_output(&viva_parse_bench_kit()->bench, index, &head, &bytes));
    return head.kind;
}

static bool ends_the_step(uint32_t outputs) {
    uint16_t last = outputs == 0 ? 0 : output_kind(outputs - 1u);
    return last == VIVA_OUTCALL_RESULT || last == VIVA_PARSE_NEXT;
}

static void check_answer(uint32_t outputs) {
    const outcall_answered *answered = (const outcall_answered *)(const void *)final_bytes;
    uint16_t operation = 0;
    if (!model_claims(&state, answered->go_seq, &operation)) {
        viva_parse_fuzz_require(outputs == 0);
        return;
    }
    viva_parse_fuzz_require(ends_the_step(outputs));
    if (answered->outcome != 0 || operation == VIVA_OP_TOKEN) viva_parse_fuzz_require(outputs == 1);
}

static void check_refusal(uint32_t outputs) {
    const ev_step_refused *refused = (const ev_step_refused *)(const void *)final_bytes;
    viva_pull_again again;
    ev_head head = {0};
    const unsigned char *bytes = NULL;
    bool pulls = refused->origin_system == BENCH_SYSTEM && viva_parse_model_refusal(&state, refused->origin_seq, &again);
    viva_parse_fuzz_require(outputs == (pulls ? 1u : 0u));
    if (!pulls) return;
    viva_parse_fuzz_require(evtest_output(&viva_parse_bench_kit()->bench, 0, &head, &bytes) && head.kind == VIVA_PULL_AGAIN);
    viva_parse_fuzz_require(memcmp(bytes, &again, sizeof again) == 0);
}

static void check_slice(uint32_t outputs) {
    const viva_parse_slice *slice = (const viva_parse_slice *)(const void *)final_bytes;
    if (outputs == 0) return;
    viva_parse_fuzz_require(state.walking != 0);
    viva_parse_fuzz_require(slice->go_seq == state.next.go_seq && ends_the_step(outputs));
    if (state.slices >= VIVA_PARSE_SLICES_MAX - 1) viva_parse_fuzz_require(output_kind(outputs - 1u) == VIVA_OUTCALL_RESULT);
}

static void check_outputs(uint32_t final) {
    uint32_t outputs = evtest_output_count(&viva_parse_bench_kit()->bench);
    if (final == 0) check_answer(outputs);
    if (final == 1) viva_parse_fuzz_require(outputs == (state.walking != 0 ? 1u : 0u));
    if (final == 2) check_slice(outputs);
    if (final == 3) check_refusal(outputs);
}

static void fold_wakes(void) {
    uint32_t wakes = evtest_wake_count(&viva_parse_bench_kit()->bench);
    for (uint32_t index = 0; index < wakes; index++) {
        evtest_wake_record seen;
        clock_wake wake;
        viva_parse_fuzz_require(evtest_wake(&viva_parse_bench_kit()->bench, index, &seen));
        wake = (clock_wake){.after_s = seen.after_s, .from_s = seen.from_s};
        viva_parse_model_fold(&model, VIVA_CLOCK_WAKE, &wake, 0);
    }
}

static void fold_after(const evtest_event *event, uint64_t seq) {
    uint32_t outputs = evtest_output_count(&viva_parse_bench_kit()->bench);
    viva_parse_model_fold(&model, event->kind, event->payload, seq);
    for (uint32_t index = 0; index < outputs; index++) {
        ev_head head = {0};
        const unsigned char *bytes = NULL;
        viva_parse_fuzz_require(evtest_output(&viva_parse_bench_kit()->bench, index, &head, &bytes));
        memcpy(payload, bytes, head.len < sizeof payload ? head.len : sizeof payload);
        if (head.len <= sizeof payload) viva_parse_model_fold(&model, head.kind, payload, head.seq);
    }
    fold_wakes();
    viva_parse_fuzz_require(evtest_kit_fold_delivery(viva_parse_bench_kit(), event) == EVTEST_OK);
    viva_parse_fuzz_require(memcmp(bench_walk(), &model, sizeof model) == 0);
}

static void fold_wild_config(fuzz_reader *reader) {
    static viva_config_set config;
    static viva_parse_config model_config;
    const viva_parse_config *held;
    take(reader, &config, sizeof config);
    memset(config.reserved, 0, sizeof config.reserved);
    viva_parse_fuzz_require(viva_parse_bench_fold(VIVA_CONFIG_SET, &config, sizeof config, true) == EVTEST_OK);
    memset(&model_config, 0, sizeof model_config);
    memcpy(model_config.terminals, config.terminals, sizeof model_config.terminals);
    model_config.start_day = config.start_day;
    model_config.terminal_count = config.terminal_count;
    model_config.start_set = config.start_set;
    held = evtest_state(&viva_parse_bench_kit()->bench, "viva.config", NULL);
    viva_parse_fuzz_require(held != NULL && memcmp(held, &model_config, sizeof model_config) == 0);
}

static void deliver_final(fuzz_reader *reader, uint32_t final, bool stored) {
    evtest_event event = {.kind = final_kinds[final], .payload = final_bytes, .time_us = (int64_t)BENCH_NOW * MICROS,
                          .stored = stored};
    uint64_t seq;
    event.len = final_event(reader, final);
    viva_parse_fuzz_require(viva_parse_bench_open());
    viva_parse_fuzz_require(evtest_kit_preset(viva_parse_bench_kit(), "viva.walk", &state, sizeof state) == EVTEST_OK);
    bench_set_blob(shared_hash, small_body);
    fold_wild_config(reader);
    seq = evtest_next_seq(&viva_parse_bench_kit()->bench);
    if (evtest_kit_deliver(viva_parse_bench_kit(), &event) != EVTEST_OK) return;
    check_outputs(final);
    fold_after(&event, seq);
}

static void fold_both(uint16_t kind) {
    const ev_selector *selector = &viva_parse_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        ev_head head = {.len = row->least, .kind = kind, .seq = next_seq + 1u};
        if (row->kind != kind) continue;
        next_seq++;
        row->fold(&state, &head, payload);
        viva_parse_model_fold(&model, kind, payload, head.seq);
        viva_parse_fuzz_require(memcmp(&state, &model, sizeof state) == 0);
    }
}

static void continuation_turn(fuzz_reader *reader) {
    uint8_t turn = take_byte(reader) % 3u;
    memset(payload, 0, sizeof payload);
    if (turn == 0) {
        memcpy(payload, &state.active, sizeof state.active);
        shape_next(reader, payload);
        fold_both(VIVA_PARSE_NEXT);
    }
    if (turn == 1) fold_both(EV_KIND_STARTED);
    if (turn == 2) state.slices = model.slices = take_byte(reader);
}

static void continuation_case(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size, .offset = 1};
    viva_parse_book *book = &state.calls[0];
    uint8_t flags = take_byte(&reader);
    memset(&state, 0, sizeof state);
    book->go_seq = 1u + (flags & 3u);
    book->call = BENCH_CALL;
    book->operation = (uint16_t)(1u + take_byte(&reader) % VIVA_OP_TOKEN);
    book->answered = (uint8_t)((flags >> 2) & 1u);
    take(&reader, book->arg, SEED_ARG_BYTES);
    state.active = book->go_seq;
    state.step_first = (flags & 8u) != 0 ? 0u : 1u;
    model = state;
    next_seq = SMALL_SEQ;
    for (uint32_t turn = 0; turn < CONTINUATION_TURNS && reader.offset < size; turn++) continuation_turn(&reader);
}

void fuzz_state_case(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size, .offset = 1};
    if ((data[0] & 1u) != 0) {
        continuation_case(data, size);
        return;
    }
    uint8_t choice = take_byte(&reader);
    uint32_t stored = take_byte(&reader) % (STORED_MAX + 1u);
    next_seq = take_byte(&reader);
    seed(&reader);
    memset(&small_page, 0, sizeof small_page);
    small_page.count = choice % SMALL_ROWS;
    small_page.blob = true;
    small_page.rows[0].wallet = 1;
    small_body = model_page_body(&small_page);
    for (uint32_t index = 0; index < stored; index++) fold_stored(&reader);
    deliver_final(&reader, (choice >> 2) % FINALS, (choice & 0x40u) != 0);
}
