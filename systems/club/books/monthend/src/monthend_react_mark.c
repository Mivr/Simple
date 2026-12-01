#include <string.h>

#include "systems/club/books/monthend/src/monthend_internal.h"

static const monthend_mark_t *stored_mark(const monthend_slice_t *slice, const monthend_mark_t *key) {
    uint32_t position = monthend_mark_at(slice, key);
    return position < monthend_marks_used(slice) ? &slice->marks[position] : NULL;
}

static uint8_t month_state_problem(const monthend_slice_t *slice, const monthend_mark_t *mark) {
    bool closed = monthend_month_closed(slice, mark->month_day);
    if (mark->item == MONTHEND_ITEM_PACKAGE_SENT) return closed ? MONTHEND_VALID : MONTHEND_REJECT_NOT_CLOSED;
    return closed ? MONTHEND_REJECT_CLOSED : MONTHEND_VALID;
}

static bool is_live(const monthend_mark_t *stored) {
    return stored != NULL && stored->action != MONTHEND_WITHDRAW;
}

static uint8_t mark_problem(const monthend_slice_t *slice, const monthend_mark_t *mark) {
    const monthend_mark_t *stored = stored_mark(slice, mark);
    uint8_t problem = monthend_mark_problem(mark);
    if (problem == MONTHEND_VALID) problem = month_state_problem(slice, mark);
    if (problem != MONTHEND_VALID) return problem;
    if (mark->action == MONTHEND_WITHDRAW && !is_live(stored)) return MONTHEND_REJECT_NOT_MARKED;
    if (stored == NULL && monthend_marks_used(slice) >= MONTHEND_MARKS_CAP) return MONTHEND_REJECT_FULL;
    return MONTHEND_VALID;
}

static bool already_held(const monthend_slice_t *slice, const monthend_mark_t *mark) {
    const monthend_mark_t *stored = stored_mark(slice, mark);
    if (!is_live(stored) || stored->action != mark->action) return false;
    return memcmp(stored->note, mark->note, sizeof mark->note) == 0;
}

void monthend_react_mark(const monthend_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    monthend_mark_t mark;
    uint8_t problem;
    if (!ev_get(command, monthend_row(MONTHEND_MARK), &mark, sizeof mark)) return;
    problem = mark_problem(slice, &mark);
    if (problem != MONTHEND_VALID) {
        monthend_refuse(out, command, mark.month_day, problem, mark.item);
        return;
    }
    if (already_held(slice, &mark)) return;
    monthend_emit(out, command, MONTHEND_MARKED, &mark, sizeof mark);
}
