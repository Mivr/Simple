#include "systems/money/books/monthend/tests/monthend_world.h"

#include <string.h>

uint8_t world_mark_outcome(const world_mark *mark) {
    bench_request request = {.kind = BOOKS_MONTHEND_CONFIRM, .length = sizeof mark->request,
                             .payload = &mark->request, .seconds = mark->seconds};
    return monthend_bench_outcome(&request);
}

uint8_t world_reopen_outcome(const world_reopen *reopen) {
    bench_request request = {.kind = BOOKS_MONTHEND_REOPEN, .length = sizeof reopen->request,
                             .payload = &reopen->request, .seconds = reopen->seconds};
    return monthend_bench_outcome(&request);
}

uint8_t world_class_outcome(const world_class *entry) {
    bench_request request = {.kind = BOOKS_MONTHEND_SET_SUPPLIER_CLASS, .length = sizeof entry->request,
                             .payload = &entry->request, .seconds = entry->seconds};
    return monthend_bench_outcome(&request);
}

uint8_t world_close_outcome(const world_close *closing) {
    uint8_t decision = monthend_close_check(bench_months(), &closing->fact, closing->seconds);
    books_monthend_rejected rejected;
    if (decision == MONTHEND_EMIT) {
        if (!monthend_bench_fold(BOOKS_MONTHEND_CLOSED, &closing->fact, sizeof closing->fact, closing->seconds)) return BENCH_ODD;
        return BENCH_ACCEPTED;
    }
    if (decision < 1u || decision > BOOKS_MONTHEND_REJECT_MAX) return BENCH_ODD;
    rejected = monthend_rejected_of(BOOKS_REQUEST_MONTHEND_CLOSE, closing->fact.month_day, decision, 0);
    if (!monthend_bench_fold(BOOKS_MONTHEND_REJECTED, &rejected, sizeof rejected, closing->seconds)) return BENCH_ODD;
    return decision;
}

bool world_close_month(int32_t month_first) {
    world_close closing = world_closing(month_first);
    return world_close_outcome(&closing) == BENCH_ACCEPTED;
}
