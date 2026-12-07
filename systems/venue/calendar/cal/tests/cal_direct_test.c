#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/src/cal_glue.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"
#include "systems/venue/calendar/cal/tests/cal_direct.h"

enum { OVER_TEXT = 57 };

static bool opened(void) {
    return cal_bench_open() && bench_seed_brand(1);
}

static bool refused_as_text(const direct_sink *sink, const void *subject) {
    return sink->commits == 1 && sink->kinds[0] == CALENDAR_REJECTED &&
           sink->bytes[0][offsetof(calendar_rejected, reason)] == CALENDAR_REJECTED_BAD_TEXT &&
           memcmp(sink->bytes[0], subject, 16) == 0;
}

static void t_a_name_longer_than_its_range_is_bad_text(ctest_t *test) {
    unsigned char tail[OVER_TEXT];
    calendar_put_name head = {.text_bytes = OVER_TEXT};
    const direct_sink *sink;
    direct_call call = {.kind = CALENDAR_PUT_NAME, .payload = &head, .payload_bytes = sizeof head, .tail = tail,
                        .tail_bytes = OVER_TEXT};
    CHECK(test, opened());
    memset(tail, 'a', sizeof tail);
    cal_bench_id(head.event_id, 4);
    call.calendar = bench_calendar();
    sink = cal_direct_run(&call);
    CHECK(test, refused_as_text(sink, head.event_id));
}

static void t_a_tail_unlike_its_length_is_bad_text(ctest_t *test) {
    unsigned char tail[8] = "abcdefgh";
    calendar_put_name head = {.text_bytes = 5};
    const direct_sink *sink;
    direct_call call = {.kind = CALENDAR_PUT_SLUG, .payload = &head, .payload_bytes = sizeof head, .tail = tail,
                        .tail_bytes = 8};
    CHECK(test, opened());
    cal_bench_id(head.event_id, 4);
    call.calendar = bench_calendar();
    sink = cal_direct_run(&call);
    CHECK(test, refused_as_text(sink, head.event_id));
    call.tail = NULL;
    call.tail_bytes = 0;
    sink = cal_direct_run(&call);
    CHECK(test, refused_as_text(sink, head.event_id));
}

static void t_a_series_tail_unlike_its_length_is_bad_text(ctest_t *test) {
    unsigned char tail[4] = "abcd";
    calendar_put_series head = {.name_bytes = 9};
    const direct_sink *sink;
    direct_call call = {.kind = CALENDAR_PUT_SERIES, .payload = &head, .payload_bytes = sizeof head, .tail = tail,
                        .tail_bytes = 4};
    CHECK(test, opened());
    bench_series_id(head.series_id, 4);
    call.calendar = bench_calendar();
    sink = cal_direct_run(&call);
    CHECK(test, refused_as_text(sink, head.series_id));
}

static void t_a_brand_tail_unlike_its_lengths_is_bad_text(ctest_t *test) {
    unsigned char tail[6] = "abcdef";
    calendar_put_brand head = {.brand = 2, .name_bytes = 3, .url_bytes = 4};
    uint8_t subject[16] = {2};
    const direct_sink *sink;
    direct_call call = {.kind = CALENDAR_PUT_BRAND, .payload = &head, .payload_bytes = sizeof head, .tail = tail,
                        .tail_bytes = 6};
    CHECK(test, opened());
    call.calendar = bench_calendar();
    sink = cal_direct_run(&call);
    CHECK(test, refused_as_text(sink, subject));
    head.name_bytes = 29;
    head.url_bytes = 0;
    call.tail_bytes = 6;
    sink = cal_direct_run(&call);
    CHECK(test, refused_as_text(sink, subject));
}

static void t_a_brand_out_of_range_beats_a_bad_tail(ctest_t *test) {
    unsigned char tail[2] = "ab";
    calendar_put_brand head = {.brand = 9, .name_bytes = 7, .url_bytes = 0};
    uint8_t subject[16] = {9};
    const direct_sink *sink;
    direct_call call = {.kind = CALENDAR_PUT_BRAND, .payload = &head, .payload_bytes = sizeof head, .tail = tail,
                        .tail_bytes = 2};
    CHECK(test, opened());
    call.calendar = bench_calendar();
    sink = cal_direct_run(&call);
    CHECK(test, sink->commits == 1 && sink->kinds[0] == CALENDAR_REJECTED);
    CHECK_EQ_U64(test, sink->bytes[0][offsetof(calendar_rejected, reason)], CALENDAR_REJECTED_BAD_BRAND);
    CHECK_EQ_MEM(test, sink->bytes[0], 16, subject, 16);
}

static void t_a_text_longer_than_its_field_is_never_equal(ctest_t *test) {
    static const char stored[VENUE_CALENDAR_TEXT] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    core_str_t same = {"aaaaaaaa", 8};
    core_str_t longer = {stored, VENUE_CALENDAR_TEXT};
    CHECK(test, cal_padded_equal(stored, 8, same));
    CHECK(test, !cal_padded_equal(stored, 8, longer));
    CHECK(test, !cal_padded_equal(stored, VENUE_CALENDAR_TEXT - 1u, longer));
    CHECK(test, cal_padded_equal(stored, VENUE_CALENDAR_TEXT, longer));
    CHECK(test, !cal_padded_equal(stored, VENUE_CALENDAR_TEXT, same));
}

CTEST_SUITE("cal_direct",
    {"a_name_longer_than_its_range_is_bad_text", t_a_name_longer_than_its_range_is_bad_text},
    {"a_tail_unlike_its_length_is_bad_text", t_a_tail_unlike_its_length_is_bad_text},
    {"a_series_tail_unlike_its_length_is_bad_text", t_a_series_tail_unlike_its_length_is_bad_text},
    {"a_brand_tail_unlike_its_lengths_is_bad_text", t_a_brand_tail_unlike_its_lengths_is_bad_text},
    {"a_brand_out_of_range_beats_a_bad_tail", t_a_brand_out_of_range_beats_a_bad_tail},
    {"a_text_longer_than_its_field_is_never_equal", t_a_text_longer_than_its_field_is_never_equal})
