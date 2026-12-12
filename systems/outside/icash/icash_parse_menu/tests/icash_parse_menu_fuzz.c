#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, FINAL_KINDS = 4, WALK_TICKS = 14, KIT_EVERY = 16, MICROS = 1000000, SMALL_SEQ = 8 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t offset;
} fuzz_reader;

static const uint16_t operations[] = {0, 1, 1, 6, 7, 8, 8, 9, 10, 2, 5};
static const uint16_t statuses[] = {200, 200, 200, 200, 429, 401, 403, 500, 204, 0, 299};
static icash_parse_menu_menu state;
static icash_parse_menu_menu model;
static _Alignas(8) unsigned char payload[FUZZ_PAYLOAD_BYTES];
static _Alignas(8) unsigned char final_bytes[OUTCALL_ANSWERED_BYTES + FUZZ_BODY_BYTES];
static _Alignas(8) unsigned char body[FUZZ_BODY_BYTES];
static _Alignas(8) unsigned char copy[FUZZ_RECORD_BYTES];
static unsigned char shared_hash[ICASH_HASH_BYTES];
static uint32_t body_length;
static uint32_t final_tail;
static uint64_t next_seq;
static bool outputs_folded;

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
    take(reader, &raw, sizeof raw);
    if ((mode & 3u) == 3u) return raw;
    return (mode & 3u) == 2u ? UINT64_MAX - (mode >> 2) : (uint64_t)(mode >> 2) % SMALL_SEQ;
}

static void seed_gos(fuzz_reader *reader) {
    for (uint32_t index = 0; index < ICASH_PARSE_MENU_GOS; index++) {
        icash_parse_menu_go *sent = &state.gos[index];
        uint8_t flags = take_byte(reader);
        sent->go_seq = take_seq(reader);
        sent->operation = take_operation(reader);
        sent->used = (uint8_t)(flags & 1u);
        sent->taken = (uint8_t)((flags >> 1) & 1u);
        take(reader, &sent->call, sizeof sent->call);
        take(reader, sent->arg, 8);
    }
    take(reader, &state.go_next, sizeof state.go_next);
}

static void seed_walk(fuzz_reader *reader) {
    icash_parse_menu_walk *walk = &state.walk;
    uint8_t flags = take_byte(reader);
    walk->open = (uint8_t)(flags & 1u);
    walk->go_seq = take_seq(reader);
    walk->operation = take_operation(reader);
    walk->phase = (uint8_t)((flags >> 1) & 7u);
    if ((flags & 0x10u) != 0) take(reader, &walk->offset, sizeof walk->offset);
    if ((flags & 0x20u) != 0) take(reader, &walk->rows, sizeof walk->rows);
    if ((flags & 0x40u) != 0) take(reader, &walk->slices, sizeof walk->slices);
    if ((flags & 0x80u) != 0) memcpy(walk->hash, shared_hash, sizeof walk->hash);
    take(reader, walk->arg, 8);
}

static void seed_range(fuzz_reader *reader, icash_parse_menu_range *range) {
    uint8_t flags = take_byte(reader);
    range->used = (uint8_t)(flags & 1u);
    range->again = (uint8_t)((flags >> 1) & 1u);
    range->low_seq = take_seq(reader);
    range->high_seq = take_seq(reader);
    range->operation = take_operation(reader);
    take(reader, range->arg, 8);
}

static void seed(fuzz_reader *reader) {
    memset(&state, 0, sizeof state);
    memset(shared_hash, 0x5A, sizeof shared_hash);
    seed_gos(reader);
    seed_walk(reader);
    seed_range(reader, &state.current);
    seed_range(reader, &state.last);
    model = state;
}

static const ev_fold *fold_row_of(uint16_t kind) {
    const ev_selector *selector = &icash_parse_menu_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static void fold_both(const ev_fold *row, const unsigned char *bytes, uint32_t length, uint64_t seq) {
    ev_head head = {.len = length, .kind = row->kind, .seq = seq};
    row->fold(&state, &head, bytes);
    menu_model_fold(&model, row->kind, bytes, seq);
    menu_fuzz_abort_unless(memcmp(&state, &model, sizeof state) == 0);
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
    uint64_t seq = (pick & 4u) != 0 ? state.walk.go_seq : state.gos[pick % ICASH_PARSE_MENU_GOS].go_seq;
    if ((pick & 8u) != 0) memcpy(bytes, &seq, sizeof seq);
}

static void fold_stored(fuzz_reader *reader) {
    const ev_selector *selector = &icash_parse_menu_module.selectors[0];
    const ev_fold *row = &selector->folds[take_byte(reader) % selector->fold_count];
    take(reader, payload, row->least);
    widen(reader, payload, row->least);
    if (row->kind == ICASH_PARSE_NEXT || row->kind == ICASH_OUTCALL_RESULT) tie_go_seq(reader, payload);
    if (row->kind == ICASH_PARSE_NEXT) {
        uint16_t operation = take_operation(reader);
        memcpy(payload + offsetof(icash_parse_next, operation), &operation, sizeof operation);
    }
    fold_both(row, payload, row->least, ++next_seq);
}

static void fold_outputs(void) {
    if (outputs_folded) return;
    outputs_folded = true;
    for (uint32_t index = 0; index < menu_fuzz_outputs(); index++) {
        const fuzz_output *made = menu_fuzz_output_at(index);
        const ev_fold *row = fold_row_of(made->head.kind);
        if (row == NULL) continue;
        memcpy(copy, made->payload, made->head.len);
        fold_both(row, copy, made->head.len, made->head.seq);
    }
    if (menu_fuzz_outputs() > 0) next_seq = menu_fuzz_output_at(menu_fuzz_outputs() - 1u)->head.seq;
}

static bool deliver(uint16_t kind, const unsigned char *bytes, uint32_t length, bool stored) {
    uint32_t tail_bytes = kind == ICASH_OUTCALL_ANSWERED ? length - (uint32_t)sizeof(outcall_answered) : 0u;
    fuzz_record record = {.payload = bytes, .length = length, .tail_bytes = tail_bytes, .seq = ++next_seq,
                          .time_us = (int64_t)BENCH_NOW * MICROS};
    outputs_folded = false;
    return menu_fuzz_host_deliver(&state, kind, &record, stored);
}

static void wake_holds(bool tick_like, uint32_t from_s, uint32_t before) {
    uint32_t need = menu_model_need(&model);
    const fuzz_output *wake = menu_fuzz_wake();
    bool owed = need > 0 && (tick_like || before == 0 || before > need);
    clock_wake posted;
    menu_fuzz_abort_unless((wake != NULL) == owed);
    if (wake != NULL) {
        memcpy(&posted, wake->payload, sizeof posted);
        menu_fuzz_abort_unless(posted.after_s == 1 && posted.from_s == (tick_like ? from_s : 0u));
        memcpy(copy, wake->payload, wake->head.len);
        fold_both(fold_row_of(ICASH_CLOCK_WAKE), copy, wake->head.len, wake->head.seq);
        next_seq = wake->head.seq > next_seq ? wake->head.seq : next_seq;
    }
    menu_fuzz_abort_unless(need == 0 || (state.wake_s > 0 && state.wake_s <= need));
}

static icash_parse_slice walk_slice;
static clock_tick tick_bytes;

static bool tick_step(const clock_tick *tick, bool stored) {
    if (!deliver(ICASH_CLOCK_TICK, (const unsigned char *)tick, sizeof *tick, stored)) return false;
    menu_fuzz_abort_unless(menu_model_tick_holds(&state));
    menu_fuzz_abort_unless(menu_fuzz_outputs() == 0 || menu_fuzz_wake() == NULL);
    memcpy(&tick_bytes, tick, sizeof tick_bytes);
    fold_both(fold_row_of(ICASH_CLOCK_TICK), (const unsigned char *)&tick_bytes, sizeof tick_bytes, next_seq);
    if (menu_fuzz_outputs() == 0) {
        wake_holds(true, tick->at_s, 0);
        return false;
    }
    memcpy(&walk_slice, menu_fuzz_output_at(0)->payload, sizeof walk_slice);
    if (!deliver(ICASH_PARSE_SLICE, (const unsigned char *)&walk_slice, sizeof walk_slice, false)) return false;
    menu_fuzz_abort_unless(menu_model_slice_holds(&state, &walk_slice));
    fold_outputs();
    wake_holds(true, tick->at_s, 0);
    return true;
}

static void walk_on(void) {
    clock_tick tick = {0};
    for (uint32_t turn = 0; turn < WALK_TICKS && state.walk.open != 0; turn++) {
        tick.at_s = turn + 1u;
        if (!tick_step(&tick, false)) return;
    }
}

static void plain_login(fuzz_reader *reader, outcall_answered *answered, uint32_t *tail_bytes) {
    static const char *const status_texts[] = {"1", "0", "2", ""};
    static const char *const messages[] = {"Session expired", "Access denied!", "Bad signature or nonce", "Other"};
    uint8_t pick = take_byte(reader);
    const char *status = status_texts[pick % 4u], *message = messages[(pick >> 2) % 4u];
    answered->plain_count = (uint8_t)(2u + ((pick >> 4) & 1u));
    answered->plain_state[0] = (uint8_t)((pick >> 5) & 1u ? 1u : 0u);
    answered->plain_state[1] = (uint8_t)((pick >> 6) & 3u);
    answered->plain_bytes_1 = (uint16_t)strlen(status);
    answered->plain_bytes_2 = (uint16_t)strlen(message);
    answered->captured = (uint32_t)(pick >> 7);
    memcpy(final_bytes + sizeof *answered, status, answered->plain_bytes_1);
    memcpy(final_bytes + sizeof *answered + answered->plain_bytes_1, message, answered->plain_bytes_2);
    *tail_bytes = answered->plain_bytes_1 + answered->plain_bytes_2;
}

static uint32_t shape_answer(fuzz_reader *reader, outcall_answered *answered, bool login) {
    uint8_t flags = take_byte(reader);
    uint32_t tail_bytes = 0;
    answered->outcome = (uint8_t)((flags & 7u) == 7u ? take_byte(reader) % 12u : 0u);
    answered->status = statuses[take_byte(reader) % (sizeof statuses / sizeof statuses[0])];
    answered->in_blob = (uint8_t)((flags >> 3) & 1u);
    answered->exchanged = (uint8_t)((flags >> 4) & 1u);
    memset(answered->reserved, 0, sizeof answered->reserved);
    if ((flags & 0x20u) == 0) memcpy(answered->blob_hash, shared_hash, sizeof answered->blob_hash);
    if (login) plain_login(reader, answered, &tail_bytes);
    if (login || answered->in_blob != 0) return tail_bytes;
    answered->body_bytes = body_length;
    memcpy(final_bytes + sizeof *answered, body, body_length);
    return body_length;
}

static outcall_answered answered;

static bool final_answer(fuzz_reader *reader, bool stored) {
    uint16_t operation = 0;
    uint32_t tail_bytes;
    take(reader, &answered, sizeof answered);
    tie_go_seq(reader, (unsigned char *)&answered);
    answered.body_bytes = 0;
    answered.plain_count = 0;
    memset(answered.plain_state, 0, sizeof answered.plain_state);
    answered.plain_bytes_1 = answered.plain_bytes_2 = answered.plain_bytes_3 = answered.plain_bytes_4 = 0;
    tail_bytes = shape_answer(reader, &answered,
                             model_claimed(&state, answered.go_seq, &operation) && operation == ICASH_OP_LOGIN);
    memcpy(final_bytes, &answered, sizeof answered);
    final_tail = tail_bytes;
    if (!deliver(ICASH_OUTCALL_ANSWERED, final_bytes, (uint32_t)sizeof answered + tail_bytes, stored)) {
        return false;
    }
    menu_fuzz_abort_unless(menu_model_answer_holds(&state, &answered));
    return true;
}

static bool final_slice(fuzz_reader *reader, bool stored) {
    icash_parse_slice slice = {.go_seq = state.walk.go_seq, .offset = state.walk.offset, .rows = state.walk.rows,
                               .phase = state.walk.phase};
    uint8_t flags = take_byte(reader);
    memcpy(slice.hash, state.walk.hash, sizeof slice.hash);
    if ((flags & 1u) != 0) take(reader, &slice.offset, sizeof slice.offset);
    if ((flags & 2u) != 0) slice.go_seq = take_seq(reader);
    if (!deliver(ICASH_PARSE_SLICE, (const unsigned char *)&slice, sizeof slice, stored)) return false;
    menu_fuzz_abort_unless(menu_model_slice_holds(&state, &slice));
    return true;
}

static ev_step_refused refused;

static bool final_refusal(fuzz_reader *reader, bool stored) {
    uint8_t flags;
    take(reader, &refused, sizeof refused);
    flags = take_byte(reader);
    refused.origin_seq = (flags & 1u) != 0 ? state.current.low_seq : state.last.high_seq;
    if ((flags & 2u) != 0) refused.origin_seq += (flags & 4u) != 0 ? 1u : UINT64_MAX;
    if ((flags & 8u) == 0) refused.origin_system = BENCH_SYSTEM;
    if (!deliver(EV_KIND_STEP_REFUSED, (const unsigned char *)&refused, sizeof refused, stored)) return false;
    menu_fuzz_abort_unless(menu_model_refusal_holds(&state, &refused, BENCH_SYSTEM));
    return true;
}

static void final_tick(fuzz_reader *reader, bool stored) {
    clock_tick tick;
    take(reader, &tick, sizeof tick);
    (void)tick_step(&tick, stored);
}

static void kit_agrees(uint16_t kind, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = final_bytes, .time_us = (int64_t)BENCH_NOW * MICROS,
                          .stored = stored};
    const evtest *bench = &menu_bench_kit()->bench;
    menu_fuzz_abort_unless(menu_bench_reset());
    menu_fuzz_abort_unless(evtest_kit_preset(menu_bench_kit(), "icash.menu", &state, sizeof state) == EVTEST_OK);
    menu_bench_set_blob(shared_hash, body, body_length);
    menu_fuzz_abort_unless(evtest_kit_deliver(menu_bench_kit(), &event) == EVTEST_OK);
    menu_fuzz_abort_unless(evtest_output_count(bench) == menu_fuzz_outputs());
    for (uint32_t index = 0; index < menu_fuzz_outputs(); index++) {
        ev_head head = {0};
        const unsigned char *bytes = NULL;
        const fuzz_output *made = menu_fuzz_output_at(index);
        menu_fuzz_abort_unless(evtest_output(bench, index, &head, &bytes) && head.kind == made->head.kind);
        menu_fuzz_abort_unless(head.len == made->head.len && memcmp(bytes, made->payload, head.len) == 0);
    }
}

static bool run_final(fuzz_reader *reader, uint8_t choice, bool stored) {
    uint32_t final = choice % FINAL_KINDS;
    if (final == 1) final_tick(reader, stored);
    if (final == 1) return false;
    if (final == 0) return final_answer(reader, stored);
    if (final == 2) return final_slice(reader, stored);
    return final_refusal(reader, stored);
}

static void settle(uint8_t choice, uint32_t before, uint32_t tick_at_s) {
    bool sliced = choice % FINAL_KINDS == 2;
    fold_outputs();
    wake_holds(sliced, tick_at_s, before);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size, .offset = 0};
    uint8_t choice = take_byte(&reader), extra = take_byte(&reader);
    uint32_t stored = take_byte(&reader) % (STORED_MAX + 1u), before, tick_at_s;
    bool stored_final = (extra & 1u) != 0, handled;
    next_seq = take_byte(&reader);
    seed(&reader);
    body_length = menu_fuzz_document(data + reader.offset, (uint32_t)(size - reader.offset), body, sizeof body);
    menu_fuzz_set_body(shared_hash, body, body_length);
    for (uint32_t index = 0; index < stored; index++) fold_stored(&reader);
    before = state.wake_s;
    tick_at_s = state.tick_at_s;
    handled = run_final(&reader, choice, stored_final);
    if (handled && (choice % FINAL_KINDS) == 0 && (extra >> 4) % KIT_EVERY == 0 && menu_fuzz_outputs() > 0) {
        kit_agrees(ICASH_OUTCALL_ANSWERED, (uint32_t)sizeof(outcall_answered) + final_tail, stored_final);
    }
    if (handled) settle(choice, before, tick_at_s);
    if ((choice & 0x40u) != 0) walk_on();
    return 0;
}
