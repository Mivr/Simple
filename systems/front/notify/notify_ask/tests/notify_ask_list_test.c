#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_ask/tests/notify_ask_bench.h"

static notify_answered filter(uint8_t show, int32_t from_day, int32_t to_day, uint16_t offset) {
    return (notify_answered){.show = show, .from_day = from_day, .to_day = to_day, .offset = offset};
}

static void t_no_arguments_list_the_open_ones_from_the_first(ctest_t *test) {
    notify_answered open = filter(NOTIFY_SHOW_OPEN, 0, NOTIFY_ASK_NO_UPPER_DAY, 0);
    CHECK(test, notify_ask_bench_open());
    CHECK(test, notify_ask_bench_read_is("{}", &open));
    CHECK(test, notify_ask_bench_read_is("{\"status\":\"open\",\"offset\":0}", &open));
}

static void t_the_header_counts_by_status(ctest_t *test) {
    notify_answered done = filter(NOTIFY_SHOW_DONE, 0, NOTIFY_ASK_NO_UPPER_DAY, 0);
    notify_answered all = filter(NOTIFY_SHOW_ALL, 0, NOTIFY_ASK_NO_UPPER_DAY, 0);
    CHECK(test, notify_ask_bench_open() && ask_bench_raise_many(3) && ask_bench_mark_done(2));
    CHECK(test, notify_ask_bench_read_is("{\"status\":\"done\"}", &done));
    CHECK(test, notify_ask_bench_read_is("{\"status\":\"all\"}", &all));
}

static void t_dates_bound_by_local_midnight_in_winter_and_summer(ctest_t *test) {
    notify_answered up_to = filter(NOTIFY_SHOW_OPEN, 0, 20787, 0);
    notify_answered one_day = filter(NOTIFY_SHOW_OPEN, 20787, 20787, 0);
    notify_answered from = filter(NOTIFY_SHOW_OPEN, 20788, NOTIFY_ASK_NO_UPPER_DAY, 0);
    notify_answered summer = filter(NOTIFY_SHOW_OPEN, 20666, 20666, 0);
    CHECK(test, notify_ask_bench_open());
    CHECK(test, notify_ask_bench_read_is("{\"to_date\":\"2026-11-30\"}", &up_to));
    CHECK(test, notify_ask_bench_read_is("{\"from_date\":\"2026-11-30\",\"to_date\":\"2026-11-30\"}", &one_day));
    CHECK(test, notify_ask_bench_read_is("{\"from_date\":\"2026-12-01\"}", &from));
    CHECK(test, notify_ask_bench_read_is("{\"from_date\":\"2026-08-01\",\"to_date\":\"2026-08-01\"}", &summer));
}

static void t_an_offset_at_or_past_the_end_shows_no_lines(ctest_t *test) {
    notify_answered third = filter(NOTIFY_SHOW_OPEN, 0, NOTIFY_ASK_NO_UPPER_DAY, 3);
    notify_answered last = filter(NOTIFY_SHOW_OPEN, 0, NOTIFY_ASK_NO_UPPER_DAY, NOTIFY_CAP);
    CHECK(test, notify_ask_bench_open() && ask_bench_raise_many(3));
    CHECK(test, notify_ask_bench_read_is("{\"offset\":3}", &third));
    CHECK(test, notify_ask_bench_read_is("{\"offset\":2048}", &last));
}

static void t_a_read_needs_no_listed_notification(ctest_t *test) {
    notify_answered all = filter(NOTIFY_SHOW_ALL, 10957, 47481, 7);
    CHECK(test, notify_ask_bench_open());
    ask_bench_list()->n_records = UINT32_MAX;
    ask_bench_list()->n_open = UINT32_MAX;
    CHECK(test, notify_ask_bench_read_is("{\"offset\":7,\"to_date\":\"2099-12-31\",\"from_date\":\"2000-01-01\",\"status\":"
                                  "\"all\"}",
                                  &all));
}

static void t_an_absent_member_keeps_its_default_and_null_is_given(ctest_t *test) {
    CHECK(test, notify_ask_bench_open());
    CHECK(test, notify_ask_bench_refused(NOTIFY_ASK_LIST, "{\"status\":null}", "status: give open, done or all."));
    CHECK(test, notify_ask_bench_refused(NOTIFY_ASK_LIST, "{\"from_date\":null}",
                                  "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."));
    CHECK(test, notify_ask_bench_refused(NOTIFY_ASK_LIST, "{\"offset\":null}", "offset: give a whole number from 0 to 2048."));
    CHECK(test, notify_ask_bench_refused(NOTIFY_ASK_MARK, "{\"notification_id\":null}",
                                  "notification_id: give a whole number from 1 to 2048."));
}

static void t_every_text_is_carried_without_a_newline(ctest_t *test) {
    const bench_sink *sink = NULL;
    CHECK(test, notify_ask_bench_open());
    sink = notify_ask_bench_ask(NOTIFY_ASK_LIST, "{\"status\":\"x\"}");
    CHECK(test, sink->commits == 1u && memchr(sink->bytes[0] + NOTIFY_ANSWERED_BYTES, '\n',
                                              sink->lengths[0] - NOTIFY_ANSWERED_BYTES) == NULL);
    sink = notify_ask_bench_ask(NOTIFY_ASK_LIST, "[]");
    CHECK(test, sink->commits == 1u && memchr(sink->bytes[0] + NOTIFY_ANSWERED_BYTES, '\n',
                                              sink->lengths[0] - NOTIFY_ANSWERED_BYTES) == NULL);
}

CTEST_SUITE("notify_ask_list",
            {"no_arguments_list_the_open_ones_from_the_first", t_no_arguments_list_the_open_ones_from_the_first},
            {"the_header_counts_by_status", t_the_header_counts_by_status},
            {"dates_bound_by_local_midnight_in_winter_and_summer",
             t_dates_bound_by_local_midnight_in_winter_and_summer},
            {"an_offset_at_or_past_the_end_shows_no_lines", t_an_offset_at_or_past_the_end_shows_no_lines},
            {"a_read_needs_no_listed_notification", t_a_read_needs_no_listed_notification},
            {"an_absent_member_keeps_its_default_and_null_is_given",
             t_an_absent_member_keeps_its_default_and_null_is_given},
            {"every_text_is_carried_without_a_newline", t_every_text_is_carried_without_a_newline})
