#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/money/books/planner/tests/planner_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { WILD_FROM = 192, STORED_FIRST_MAX = 24, OPS_MAX = 64, MODEL_OPS = 9, MODEL_BULK_MAX = 80 };

static const int64_t MODEL_REFUSED_CENTS = -10000000001;

static model_world model;

static bool fuzz_rejection(uint8_t refusal) {
    return refusal == PLANNER_FAIL_REJECTED || refusal == PLANNER_FAIL_NOT_RECORDED || refusal == PLANNER_FAIL_INCOMPLETE;
}

static void check_tail(uint16_t kind, const books_answered *answered) {
    core_str_t tail = direct_answer_text();
    uint32_t item = 0, outcome = 0;
    uint8_t note = 0, code = 0;
    fuzz_require(answered->text_bytes == tail.len);
    if (kind == BOOKS_APPLY_SUGGESTIONS) {
        fuzz_require(answered->item <= answered->count && answered->item <= PLANNER_APPLY_MAX);
        fuzz_require(tail.len == (size_t)answered->item * PLANNER_APPLY_LINE_BYTES);
        for (uint32_t line = 0; line < answered->item; line++) fuzz_require(planner_apply_line(tail, line, &item, &outcome));
        fuzz_require(direct_count(BOOKS_RECON_MEMBER_ADDED) <= PLANNER_RECORDS_MAX);
        return;
    }
    fuzz_require(tail.len % PLANNER_NOTE_LINE_BYTES == 0u);
    for (uint32_t line = 0; line < planner_note_lines(tail); line++) fuzz_require(planner_note_line(tail, line, &note, &code));
}

void fuzz_check_sound(uint16_t kind, const call_request *call) {
    const books_answered *answered = direct_answer();
    fuzz_require(direct_sound() && direct_count(BOOKS_ANSWERED_MATCH) == 1);
    fuzz_require(memcmp(&answered->call, call, sizeof *call) == 0);
    fuzz_require(answered->outcome == BOOKS_OUTCOME_DONE || answered->outcome == BOOKS_OUTCOME_REFUSED);
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && !fuzz_rejection(answered->refusal)) {
        fuzz_require(direct_total() == 1);
    }
    if (kind == BOOKS_MATCH && answered->outcome == BOOKS_OUTCOME_DONE) {
        fuzz_require(direct_count(BOOKS_RECON_REJECTED) == 0u);
        fuzz_require(answered->count == 0u || direct_count(BOOKS_RECON_MEMBER_ADDED) >= 1u);
    }
    check_tail(kind, answered);
}

void fuzz_check_answer(uint16_t kind, const call_request *call, const model_answer *expected) {
    const books_answered *answered = direct_answer();
    bool same = answered->outcome == expected->outcome && answered->refusal == expected->refusal;
    same = same && answered->reopens == expected->reopens && direct_total() == expected->total;
    if (!same || answered->match != expected->match) {
        fprintf(stderr, "kind %u: outcome %u/%u refusal %u/%u reopens %u/%u total %u/%u match %u/%u\n", kind,
                answered->outcome, expected->outcome, answered->refusal, expected->refusal, answered->reopens,
                expected->reopens, direct_total(), expected->total, answered->match, expected->match);
        fuzz_require(false);
    }
    fuzz_check_sound(kind, call);
}

static void model_put_line(int64_t cents, int32_t day) {
    uint32_t line;
    if (model.n_lines >= MODEL_LINES) return;
    line = scene_line(1, "2026-01-01", cents, SCENE_KIND_FEE);
    fuzz_require(line == model.n_lines + 1u && model_add_line(&model, cents, day));
    scene_book()->lines[line - 1u].line.booked_day = day;
}

static void model_line_op(fuzz_cursor *cursor) {
    int64_t cents = fuzz_cents(cursor);
    model_put_line(cents, MODEL_FIRST_DAY + (int32_t)(fuzz_word(cursor) % MODEL_DAYS));
}

static void model_bulk_op(fuzz_cursor *cursor) {
    uint32_t count = fuzz_byte(cursor) % MODEL_BULK_MAX + 1u;
    int64_t cents = fuzz_byte(cursor) < 96u ? MODEL_REFUSED_CENTS - (int64_t)fuzz_word(cursor) : fuzz_cents(cursor);
    int32_t day = MODEL_FIRST_DAY + (int32_t)(fuzz_word(cursor) % MODEL_DAYS);
    if (model.n_lines > 0u && fuzz_byte(cursor) < 160u) day = model.lines[model.n_lines - 1u].day;
    for (uint32_t made = 0; made < count; made++) model_put_line(cents, day);
}

static void model_apply_op(fuzz_cursor *cursor) {
    static model_applied expected;
    books_apply_suggestions apply;
    uint8_t pick = fuzz_byte(cursor);
    int32_t day = MODEL_FIRST_DAY + (int32_t)(fuzz_word(cursor) % MODEL_DAYS);
    if (model.n_lines > 0u && pick < 224u) day = model.lines[pick % model.n_lines].day;
    memset(&apply, 0, sizeof apply);
    apply.call = direct_call();
    apply.month_day = model_month_first(day);
    apply.account = (uint8_t)(fuzz_byte(cursor) % 4u);
    model_apply_month(&model, apply.month_day, apply.account, &expected);
    fuzz_require(direct_handle(BOOKS_APPLY_SUGGESTIONS, &apply, sizeof apply));
    fuzz_check_applied(&apply.call, &expected);
    model_apply_made(&model, &expected);
}

static void model_close_op(fuzz_cursor *cursor) {
    books_monthend_closed closed;
    int32_t month = model_month_first(MODEL_FIRST_DAY + (int32_t)(fuzz_word(cursor) % MODEL_DAYS));
    if (fuzz_byte(cursor) >= 32u || !model_close(&model, month)) return;
    memset(&closed, 0, sizeof closed);
    closed.month_day = month;
    closed.person = SCENE_PERSON;
    fuzz_require(scene_fold(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed));
}

static void model_match_op(fuzz_cursor *cursor) {
    uint32_t ref = fuzz_byte(cursor) % (model.n_lines + 2u);
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, ref)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    call_request call = direct_call();
    model_answer expected = model_fee_match(&model, ref);
    if (ref == 0u) return;
    (void)direct_match(members, 1, &fee);
    fuzz_check_answer(BOOKS_MATCH, &call, &expected);
    model_apply(&model, BOOKS_MATCH, ref, &expected);
}

static void model_given_op(fuzz_cursor *cursor) {
    uint32_t ref = fuzz_byte(cursor) % model.n_lines + 1u;
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, ref)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    call_request call = direct_call();
    int64_t cents = model.lines[ref - 1u].cents;
    model_answer expected;
    fee.reason_cents_given = 1;
    fee.reason_cents = (int64_t)(fuzz_word(cursor) % 100000000u) + 1;
    if (fuzz_byte(cursor) < 128u && cents < 0 && cents >= -100000000) fee.reason_cents = -cents;
    expected = model_given_match(&model, ref, fee.reason_cents);
    (void)direct_match(members, 1, &fee);
    fuzz_check_answer(BOOKS_MATCH, &call, &expected);
    model_apply(&model, BOOKS_MATCH, ref, &expected);
}

static void model_void_op(fuzz_cursor *cursor) {
    uint32_t ref = fuzz_byte(cursor) % (model.n_lines + 2u) + 1u;
    uint8_t reason = (uint8_t)(fuzz_byte(cursor) % 3u + 1u);
    call_request call = direct_call();
    model_answer expected = model_void_line(&model, ref);
    (void)direct_void(BOOKS_VOID_LINE, ref, reason);
    fuzz_check_answer(BOOKS_VOID, &call, &expected);
    model_apply(&model, BOOKS_VOID, ref, &expected);
}

static void model_unmatch_op(fuzz_cursor *cursor) {
    uint32_t match = fuzz_byte(cursor) % (model.n_matches + 2u) + 1u;
    call_request call = direct_call();
    model_answer expected = model_unmatch(&model, match);
    (void)direct_unmatch(match, "fuzz");
    fuzz_check_answer(BOOKS_UNMATCH, &call, &expected);
    model_apply(&model, BOOKS_UNMATCH, match, &expected);
}

static void model_op(fuzz_cursor *cursor) {
    uint8_t pick = fuzz_byte(cursor) % MODEL_OPS;
    if (pick <= 1u) model_line_op(cursor);
    if (pick == 2u) model_close_op(cursor);
    if (pick == 3u) model_match_op(cursor);
    if (pick == 4u) model_void_op(cursor);
    if (pick == 5u) model_unmatch_op(cursor);
    if (pick == 6u && model.n_lines > 0u) model_given_op(cursor);
    if (pick == 7u) model_bulk_op(cursor);
    if (pick == 8u) model_apply_op(cursor);
}

static void wild_run(fuzz_cursor *cursor, uint8_t start) {
    uint8_t stored_first = start % STORED_FIRST_MAX;
    for (uint8_t count = 0; count < stored_first && cursor->position < cursor->size; count++) stored_fold(cursor);
    for (uint32_t count = 0; count < OPS_MAX && cursor->position < cursor->size; count++) {
        if (fuzz_byte(cursor) % 3u == 0u) stored_fold(cursor);
        else wild_request(cursor);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_cursor cursor = {.data = data, .size = size, .position = 0};
    uint8_t start = fuzz_byte(&cursor);
    fuzz_require(scene_open() && scene_match_world());
    model_reset(&model);
    if (start >= WILD_FROM) {
        wild_run(&cursor, start);
        return 0;
    }
    for (uint32_t count = 0; count < OPS_MAX && cursor.position < size; count++) model_op(&cursor);
    return 0;
}
