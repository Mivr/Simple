#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static direct_sink sink;

static int32_t october(void) {
    return world_month("2026-10");
}

static uint8_t direct_reason(uint16_t kind, const void *payload, uint32_t length, int64_t seconds) {
    bench_request request = {.kind = kind, .length = length, .payload = payload, .seconds = seconds};
    monthend_bench_direct(&request, bench_months(), seconds * BENCH_MICROS, &sink);
    if (sink.commits != 2u || sink.kinds[0] != BOOKS_MONTHEND_REJECTED) return 0;
    return sink.bytes[0][offsetof(books_monthend_rejected, reason)];
}

static void t_a_note_whose_length_is_not_its_bytes_is_a_bad_field(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, "A note");
    CHECK(test, monthend_bench_open());
    mark.request.note_len = 5;
    CHECK_EQ_U64(test, direct_reason(BOOKS_MONTHEND_CONFIRM, &mark.request, sizeof mark.request, mark.seconds),
                 BOOKS_MONTHEND_REJECT_BAD_FIELD);
    mark.request.note_len = MONTHEND_NOTE_BYTES + 1u;
    CHECK_EQ_U64(test, direct_reason(BOOKS_MONTHEND_CONFIRM, &mark.request, sizeof mark.request, mark.seconds),
                 BOOKS_MONTHEND_REJECT_BAD_FIELD);
    mark.request.note_len = 6;
    mark.request.reserved[6] = 1;
    CHECK_EQ_U64(test, direct_reason(BOOKS_MONTHEND_CONFIRM, &mark.request, sizeof mark.request, mark.seconds),
                 BOOKS_MONTHEND_REJECT_BAD_FIELD);
    mark.request.reserved[6] = 0;
    CHECK_EQ_U64(test, direct_reason(BOOKS_MONTHEND_CONFIRM, &mark.request, sizeof mark.request, mark.seconds), 0);
    CHECK_EQ_U64(test, sink.kinds[0], BOOKS_MONTHEND_MARKED);
}

static void t_a_reason_whose_length_is_not_its_bytes_is_a_bad_field(ctest_t *test) {
    world_reopen reopen = world_reopening(october(), "Reason");
    CHECK(test, monthend_bench_open());
    CHECK(test, world_close_month(october()));
    reopen.request.reason_len = 3;
    CHECK_EQ_U64(test, direct_reason(BOOKS_MONTHEND_REOPEN, &reopen.request, sizeof reopen.request, reopen.seconds),
                 BOOKS_MONTHEND_REJECT_BAD_FIELD);
    reopen.request.reason_len = 6;
    reopen.request.reserved[2] = 9;
    CHECK_EQ_U64(test, direct_reason(BOOKS_MONTHEND_REOPEN, &reopen.request, sizeof reopen.request, reopen.seconds),
                 BOOKS_MONTHEND_REJECT_BAD_FIELD);
    reopen.request.reserved[2] = 0;
    CHECK_EQ_U64(test, direct_reason(BOOKS_MONTHEND_REOPEN, &reopen.request, sizeof reopen.request, reopen.seconds), 0);
    CHECK_EQ_U64(test, sink.kinds[0], BOOKS_MONTHEND_REOPENED);
}

static void t_an_eik_whose_length_is_not_its_bytes_is_a_bad_field(ctest_t *test) {
    world_class entry = world_class_of(world_eik_long, BOOKS_CLASS_RENT);
    books_monthend_rejected rejected;
    CHECK(test, monthend_bench_open());
    entry.request.eik_len = 9;
    CHECK_EQ_U64(test, direct_reason(BOOKS_MONTHEND_SET_SUPPLIER_CLASS, &entry.request, sizeof entry.request,
                                     entry.seconds),
                 BOOKS_MONTHEND_REJECT_BAD_FIELD);
    memcpy(&rejected, sink.bytes[0], sizeof rejected);
    CHECK_EQ_U64(test, rejected.request, BOOKS_REQUEST_MONTHEND_SET_SUPPLIER_CLASS);
    CHECK_EQ_I64(test, rejected.month_day, 0);
    CHECK_EQ_U64(test, rejected.item, 0);
    CHECK_EQ_U64(test, sink.kinds[1], BOOKS_ANSWERED_PNL);
}

static void t_the_direct_answer_carries_the_note_in_its_tail(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, "A note");
    bench_request request = {.kind = BOOKS_MONTHEND_CONFIRM, .length = sizeof mark.request, .payload = &mark.request,
                             .seconds = mark.seconds};
    CHECK(test, monthend_bench_open());
    monthend_bench_direct(&request, bench_months(), mark.seconds * BENCH_MICROS, &sink);
    CHECK_EQ_U64(test, sink.commits, 2);
    CHECK_EQ_U64(test, sink.lengths[1], sizeof(books_answered) + 6u);
}

CTEST_SUITE("monthend_direct",
    {"a_note_whose_length_is_not_its_bytes_is_a_bad_field", t_a_note_whose_length_is_not_its_bytes_is_a_bad_field},
    {"a_reason_whose_length_is_not_its_bytes_is_a_bad_field", t_a_reason_whose_length_is_not_its_bytes_is_a_bad_field},
    {"an_eik_whose_length_is_not_its_bytes_is_a_bad_field", t_an_eik_whose_length_is_not_its_bytes_is_a_bad_field},
    {"the_direct_answer_carries_the_note_in_its_tail", t_the_direct_answer_carries_the_note_in_its_tail})
