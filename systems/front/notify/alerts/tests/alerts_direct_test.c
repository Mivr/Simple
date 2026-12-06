#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"
#include "systems/front/notify/alerts/tests/alerts_direct.h"

static alerts_direct_sink sink;
static alerts_list kept;
static unsigned char tail_bytes[NOTIFY_NOTE_MAX + 8];

static notify_raise raise_with(uint16_t title_bytes) {
    notify_raise raise = {.kind = NOTIFY_KIND_INVOICE_UNPAID, .title_bytes = title_bytes, .night = BENCH_NIGHT};
    alerts_bench_subject(raise.subject, 31);
    return raise;
}

static alerts_direct_call raise_call(const notify_raise *raise, uint32_t bytes) {
    return (alerts_direct_call){.kind = NOTIFY_RAISE, .payload = raise, .payload_bytes = sizeof *raise,
                                .tail = tail_bytes, .tail_bytes = bytes, .list = alerts_bench_list()};
}

static bool rejected_bad_field(void) {
    return sink.commits == 1 && sink.kinds[0] == NOTIFY_REJECTED &&
           sink.bytes[0][offsetof(notify_rejected, reason)] == NOTIFY_REJECT_BAD_FIELD;
}

static void t_a_raise_whose_tail_differs_from_its_title_bytes_is_rejected(ctest_t *test) {
    notify_raise raise = raise_with(10);
    alerts_direct_call call;
    memset(tail_bytes, 'a', sizeof tail_bytes);
    CHECK(test, alerts_bench_open());
    call = raise_call(&raise, 9);
    alerts_direct_run(&call, &sink);
    CHECK(test, rejected_bad_field());
    call = raise_call(&raise, 11);
    alerts_direct_run(&call, &sink);
    CHECK(test, rejected_bad_field());
    call = raise_call(&raise, 10);
    alerts_direct_run(&call, &sink);
    CHECK(test, sink.commits == 1 && sink.kinds[0] == NOTIFY_OPENED);
}

static void t_a_title_with_a_zero_byte_or_over_32_bytes_is_rejected(ctest_t *test) {
    notify_raise raise = raise_with(6);
    alerts_direct_call call;
    memcpy(tail_bytes, "Paid\0x", 6);
    CHECK(test, alerts_bench_open());
    call = raise_call(&raise, 6);
    alerts_direct_run(&call, &sink);
    CHECK(test, rejected_bad_field());
    memset(tail_bytes, 'a', sizeof tail_bytes);
    raise = raise_with(NOTIFY_TITLE_MAX + 1u);
    call = raise_call(&raise, NOTIFY_TITLE_MAX + 1u);
    alerts_direct_run(&call, &sink);
    CHECK(test, rejected_bad_field());
    raise = raise_with(0);
    call = raise_call(&raise, 0);
    alerts_direct_run(&call, &sink);
    CHECK(test, rejected_bad_field());
}

static notify_mark_done mark_with(uint16_t note_bytes) {
    return (notify_mark_done){.call = alerts_bench_call(BENCH_PERSON), .notification = 1, .note_bytes = note_bytes};
}

static alerts_direct_call mark_call(const notify_mark_done *mark, uint32_t bytes) {
    return (alerts_direct_call){.kind = NOTIFY_MARK_DONE, .payload = mark, .payload_bytes = sizeof *mark,
                                .tail = tail_bytes, .tail_bytes = bytes, .list = alerts_bench_list()};
}

static bool refused_bad_field(void) {
    return sink.commits == 2 && sink.kinds[0] == NOTIFY_REFUSED && sink.kinds[1] == NOTIFY_ANSWERED &&
           sink.bytes[0][offsetof(notify_refused, reason)] == NOTIFY_REJECT_BAD_FIELD &&
           sink.bytes[1][offsetof(notify_answered, reason)] == NOTIFY_REJECT_BAD_FIELD;
}

static void t_a_mark_done_whose_tail_differs_from_its_note_bytes_is_refused(ctest_t *test) {
    notify_mark_done mark = mark_with(5);
    alerts_direct_call call;
    memset(tail_bytes, 'n', sizeof tail_bytes);
    CHECK(test, alerts_bench_open() && alerts_bench_fill(1));
    call = mark_call(&mark, 4);
    alerts_direct_run(&call, &sink);
    CHECK(test, refused_bad_field());
    call = mark_call(&mark, 6);
    alerts_direct_run(&call, &sink);
    CHECK(test, refused_bad_field());
    call = mark_call(&mark, 5);
    alerts_direct_run(&call, &sink);
    CHECK(test, sink.commits == 2 && sink.kinds[0] == NOTIFY_DONE);
}

static void t_a_note_over_160_bytes_is_refused_bad_field_by_the_handler(ctest_t *test) {
    notify_mark_done mark = mark_with(NOTIFY_NOTE_MAX + 1u);
    alerts_direct_call call;
    memset(tail_bytes, 'n', sizeof tail_bytes);
    CHECK(test, alerts_bench_open() && alerts_bench_fill(1));
    call = mark_call(&mark, NOTIFY_NOTE_MAX + 1u);
    alerts_direct_run(&call, &sink);
    CHECK(test, refused_bad_field());
}

typedef struct broken_field {
    size_t offset;
    size_t bytes;
    uint64_t value;
} broken_field;

static const broken_field broken_fields[] = {
    {offsetof(call_request, ticket.tool), 2, CALL_TOOL_MAX + 1u},
    {offsetof(call_request, ticket.caller), 1, 0},
    {offsetof(call_request, ticket.caller), 1, CALL_CALLER_LOGGED + 1u},
    {offsetof(call_request, ticket.reserved), 1, 1},
    {offsetof(call_request, address.slot), 2, 0},
    {offsetof(call_request, address.slot), 2, CALL_SLOT_MAX + 1u},
    {offsetof(call_request, address.system), 2, 0},
    {offsetof(call_request, address.system), 2, CALL_SYSTEM_MAX + 1u},
    {offsetof(call_request, args_bytes), 4, CALL_ARGS_MAX + 1u},
};

static void t_a_mark_done_with_a_call_outside_its_ranges_is_dropped(ctest_t *test) {
    notify_mark_done mark;
    alerts_direct_call call;
    CHECK(test, alerts_bench_open() && alerts_bench_fill(1));
    for (uint32_t variant = 0; variant < sizeof broken_fields / sizeof broken_fields[0]; variant++) {
        mark = mark_with(0);
        memcpy((unsigned char *)&mark + broken_fields[variant].offset, &broken_fields[variant].value,
               broken_fields[variant].bytes);
        call = mark_call(&mark, 0);
        alerts_direct_run(&call, &sink);
        CHECK_EQ_U64(test, sink.reserves, 0);
    }
}

static void t_without_the_list_a_raise_and_a_mark_done_emit_nothing(ctest_t *test) {
    notify_raise raise = raise_with(4);
    notify_mark_done mark = mark_with(0);
    alerts_direct_call call = raise_call(&raise, 4);
    memset(tail_bytes, 'a', sizeof tail_bytes);
    call.list = NULL;
    alerts_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    call = mark_call(&mark, 0);
    call.list = NULL;
    alerts_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

static void t_a_bad_stored_title_is_answered_from_the_raise_not_the_record(ctest_t *test) {
    notify_raise raise = raise_with(5);
    alerts_direct_call call;
    memcpy(tail_bytes, "Again", 5);
    CHECK(test, alerts_bench_open());
    call = raise_call(&raise, 5);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_INVOICE_UNPAID, 31), 1);
    kept = *alerts_bench_list();
    kept.records[0].title_bytes = 0;
    call.list = &kept;
    alerts_direct_run(&call, &sink);
    CHECK(test, sink.commits == 1 && sink.kinds[0] == NOTIFY_OPENED);
    CHECK_EQ_U64(test, sink.lengths[0], NOTIFY_OPENED_BYTES + 5u);
    CHECK_EQ_MEM(test, sink.bytes[0] + NOTIFY_OPENED_BYTES, 5, "Again", 5);
}

CTEST_SUITE("alerts_direct",
            {"a_raise_whose_tail_differs_from_its_title_bytes_is_rejected",
             t_a_raise_whose_tail_differs_from_its_title_bytes_is_rejected},
            {"a_title_with_a_zero_byte_or_over_32_bytes_is_rejected",
             t_a_title_with_a_zero_byte_or_over_32_bytes_is_rejected},
            {"a_mark_done_whose_tail_differs_from_its_note_bytes_is_refused",
             t_a_mark_done_whose_tail_differs_from_its_note_bytes_is_refused},
            {"a_note_over_160_bytes_is_refused_bad_field_by_the_handler",
             t_a_note_over_160_bytes_is_refused_bad_field_by_the_handler},
            {"a_mark_done_with_a_call_outside_its_ranges_is_dropped",
             t_a_mark_done_with_a_call_outside_its_ranges_is_dropped},
            {"without_the_list_a_raise_and_a_mark_done_emit_nothing",
             t_without_the_list_a_raise_and_a_mark_done_emit_nothing},
            {"a_bad_stored_title_is_answered_from_the_raise_not_the_record",
             t_a_bad_stored_title_is_answered_from_the_raise_not_the_record})
