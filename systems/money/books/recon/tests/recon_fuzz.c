#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/recon/src/recon_glue.h"
#include "systems/money/books/recon/tests/recon_bench.h"
#include "systems/money/books/recon/tests/recon_fuzz_check.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, STORED_MAX = 12, INPUT_MAX = 16, KIT_ONE_IN = 64, POOL_PRESET = 8 };

static model_book model;
static model_step step;
static model_view view;
static recon_draft draft;
static char notes[MODEL_PENDING][FUZZ_TEXT_BYTES];
static uint64_t runs_seen;
static bool kit_run;
static _Alignas(8) unsigned char payload[sizeof(books_recon_member_added) + FUZZ_TEXT_BYTES];
static const ev_head fold_head = {.len = 0, .kind = 0, .reserved = 0, .seq = 1, .cause = 0, .time_us = 0};

static ev_bytes bytes_of(const char *text, uint32_t length) {
    ev_bytes tail = {.bytes = (const unsigned char *)text, .len = length};
    return tail;
}

static bool kit_takes(uint16_t kind, const void *fixed, uint32_t fixed_len, ev_bytes tail) {
    evtest_rc result;
    if (!kit_run) return true;
    memcpy(payload, fixed, fixed_len);
    if (tail.len > 0) memcpy(payload + fixed_len, tail.bytes, tail.len);
    result = recon_bench_fold(kind, payload, fixed_len + tail.len);
    recon_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
    return result == EVTEST_OK;
}

static void fold_member(const books_recon_member_added *member, const char *text, uint32_t length) {
    model_text tail = {.bytes = text, .length = length};
    if (!kit_takes(BOOKS_RECON_MEMBER_ADDED, member, sizeof *member, bytes_of(text, length))) return;
    recon_matches_on_member_added(world_book(), &fold_head, member, bytes_of(text, length));
    recon_fuzz_require(model_fold_member(&model, member, tail));
}

static void fold_dissolved(const books_recon_dissolved *dissolved, const char *text, uint32_t length) {
    model_text tail = {.bytes = text, .length = length};
    if (!kit_takes(BOOKS_RECON_DISSOLVED, dissolved, sizeof *dissolved, bytes_of(text, length))) return;
    recon_matches_on_dissolved(world_book(), &fold_head, dissolved, bytes_of(text, length));
    recon_fuzz_require(model_fold_dissolved(&model, dissolved, tail));
}

static void fold_rejected(const books_recon_rejected *rejected) {
    if (!kit_takes(BOOKS_RECON_REJECTED, rejected, sizeof *rejected, bytes_of(NULL, 0))) return;
    recon_matches_on_rejected(world_book(), &fold_head, rejected);
    recon_model_fold_rejected(&model);
}

static void fold_stored(const uint8_t *seed) {
    static fuzz_stored record;
    model_text tail = {.bytes = record.tail, .length = record.tail_length};
    fuzz_read_stored(seed, world_book()->n_matches, &record);
    tail.length = record.tail_length;
    if (record.kind == BOOKS_RECON_MEMBER_ADDED) fold_member(&record.member, record.tail, record.tail_length);
    if (record.kind == BOOKS_RECON_DISSOLVED) fold_dissolved(&record.dissolved, record.tail, record.tail_length);
    if (record.kind == BOOKS_RECON_REJECTED) fold_rejected(&record.rejected);
    if (record.kind != BOOKS_RECON_TEXT_SET) return;
    if (!kit_takes(BOOKS_RECON_TEXT_SET, &record.text_set, sizeof record.text_set,
                   bytes_of(record.tail, record.tail_length))) {
        return;
    }
    recon_matches_on_text_set(world_book(), &fold_head, &record.text_set, bytes_of(record.tail, record.tail_length));
    recon_fuzz_require(model_fold_text(&model, &record.text_set, tail));
}

static void flush_step(void) {
    for (uint32_t position = 0; position < draft.count; position++) {
        const books_recon_member_added *fact = &draft.member[position];
        fold_member(fact, notes[position], fact->note_len);
    }
    recon_draft_clear(&draft);
    memset(&step, 0, sizeof step);
}

static void deliver_dissolve(const fuzz_input *input) {
    recon_dissolving dissolving = {.dissolved = input->dissolved, .reason = {input->text, input->text_length},
                                   .seconds = input->seconds};
    uint8_t problem;
    books_recon_rejected rejected;
    flush_step();
    problem = recon_dissolve_check(world_reads(), &dissolving);
    recon_fuzz_require(problem == model_check_dissolve(&view, input));
    if (problem == RECON_VALID) {
        fold_dissolved(&input->dissolved, input->text, input->dissolved.reason_len);
        return;
    }
    rejected = recon_rejected_dissolve(input->dissolved.match, problem);
    fold_rejected(&rejected);
}

static void deliver_member(const fuzz_input *input) {
    recon_candidate candidate = {.member = input->member, .note = {input->text, input->text_length},
                                 .seconds = input->seconds};
    books_recon_member_added fact, expected;
    books_recon_rejected rejected;
    uint8_t problem;
    if (input->member.kind == BOOKS_MEMBER_LINE) candidate.line = world_line_facts(input->member.ref);
    problem = recon_member_check(world_reads(), &draft, &candidate, &fact);
    recon_fuzz_require(problem == model_check_member(&view, input, &expected));
    if (problem != RECON_VALID) {
        rejected = recon_rejected_member(&input->member, problem);
        fold_rejected(&rejected);
        return;
    }
    recon_fuzz_require(memcmp(&fact, &expected, sizeof fact) == 0 && draft.count < MODEL_PENDING);
    memcpy(notes[draft.count], input->text, fact.note_len);
    recon_fuzz_require(model_step_add(&step, &model, &fact));
    recon_fuzz_require(recon_draft_add(&draft, world_book(), &fact));
}

static void deliver(const uint8_t *seed) {
    static fuzz_input input;
    fuzz_read_input(seed, world_book()->n_matches + draft.opened, &input);
    if (input.dissolve) deliver_dissolve(&input);
    else deliver_member(&input);
}

static bool kit_reset(void) {
    static bool opened;
    static uint32_t base_used;
    static uint64_t base_seq;
    evtest_kit *kit = recon_bench_kit();
    if (!opened || evtest_kit_spoiled(kit)) {
        if (recon_bench_open() != EVTEST_OK) return false;
        base_used = kit->journal_used;
        base_seq = kit->bench.next_seq;
        opened = true;
    }
    kit->journal_used = base_used;
    kit->bench.next_seq = base_seq;
    return evtest_kit_refold(kit) == EVTEST_OK;
}


int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / FUZZ_SEED_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (STORED_MAX + 1u);
    uint8_t flags = size < HEADER_BYTES ? 0 : data[1];
    kit_run = runs_seen++ % KIT_ONE_IN == 0 && (flags & POOL_PRESET) == 0;
    recon_fuzz_require(fuzz_build_world(flags, &view));
    recon_model_reset(&model, world_book()->pool_used);
    memset(&step, 0, sizeof step);
    recon_draft_clear(&draft);
    view.book = &model;
    view.step = &step;
    if (kit_run) recon_fuzz_require(kit_reset());
    if (count > stored + INPUT_MAX) count = stored + INPUT_MAX;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + HEADER_BYTES + index * FUZZ_SEED_BYTES;
        if (index < stored) fold_stored(seed);
        else deliver(seed);
    }
    flush_step();
    fuzz_compare(&model);
    if (kit_run) recon_fuzz_require(memcmp(recon_bench_book(), world_book(), sizeof(recon_matches)) == 0);
    return 0;
}
