#include <stdint.h>
#include <string.h>

#include "systems/money/books/planner/tests/planner_fuzz.h"

static bool fuzz_rejection(uint8_t refusal) {
    return refusal == PLANNER_FAIL_REJECTED || refusal == PLANNER_FAIL_NOT_RECORDED || refusal == PLANNER_FAIL_INCOMPLETE;
}

static void check_tail(uint16_t kind, const books_answered *answered) {
    core_str_t tail = direct_answer_text();
    uint32_t item = 0, outcome = 0;
    uint8_t note = 0, code = 0;
    planner_fuzz_require(answered->text_bytes == tail.len);
    if (kind == BOOKS_APPLY_SUGGESTIONS) {
        planner_fuzz_require(answered->item <= answered->count && answered->item <= PLANNER_APPLY_MAX);
        planner_fuzz_require(tail.len == (size_t)answered->item * PLANNER_APPLY_LINE_BYTES);
        for (uint32_t line = 0; line < answered->item; line++) planner_fuzz_require(planner_apply_line(tail, line, &item, &outcome));
        planner_fuzz_require(direct_count(BOOKS_RECON_MEMBER_ADDED) <= PLANNER_RECORDS_MAX);
        return;
    }
    planner_fuzz_require(tail.len % PLANNER_NOTE_LINE_BYTES == 0u);
    for (uint32_t line = 0; line < planner_note_lines(tail); line++) planner_fuzz_require(planner_note_line(tail, line, &note, &code));
}

void fuzz_check_sound(uint16_t kind, const call_request *call) {
    const books_answered *answered = direct_answer();
    planner_fuzz_require(direct_sound() && direct_count(BOOKS_ANSWERED_MATCH) == 1);
    planner_fuzz_require(memcmp(&answered->call, call, sizeof *call) == 0);
    planner_fuzz_require(answered->outcome == BOOKS_OUTCOME_DONE || answered->outcome == BOOKS_OUTCOME_REFUSED);
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && !fuzz_rejection(answered->refusal)) {
        planner_fuzz_require(direct_total() == 1);
    }
    if (kind == BOOKS_MATCH && answered->outcome == BOOKS_OUTCOME_DONE) {
        planner_fuzz_require(direct_count(BOOKS_RECON_REJECTED) == 0u);
        planner_fuzz_require(answered->count == 0u || direct_count(BOOKS_RECON_MEMBER_ADDED) >= 1u);
    }
    check_tail(kind, answered);
}
