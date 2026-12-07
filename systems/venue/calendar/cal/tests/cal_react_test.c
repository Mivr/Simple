#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"
#include "systems/venue/calendar/cal/tests/cal_direct.h"

enum { CAP_NAME = 28, CAP_URL = 40 };

static bool open_with_brand_one(void) {
    return cal_bench_open() && bench_seed_brand(1);
}

static uint32_t import_one_full_event(unsigned number, const char *name) {
    calendar_put_event core = bench_core(number, 1000, 2000, 2);
    uint32_t total = 0;
    (void)bench_put_brand(2, "Second Brand", "https://events.example/e/");
    total += bench_outputs();
    (void)bench_put_event(&core);
    total += bench_outputs();
    (void)bench_put_text(CALENDAR_PUT_NAME, number, name);
    total += bench_outputs();
    (void)bench_put_text(CALENDAR_PUT_SLUG, number, "invented-slug");
    return total + bench_outputs();
}

static void t_first_import_emits_one_fact_per_command(ctest_t *test) {
    calendar_put_event core = bench_core(1, 1000, 2000, 1);
    CHECK(test, open_with_brand_one());
    cal_bench_set_time(cal_bench_seconds(77));
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK_EQ_I64(test, cal_bench_time(0), cal_bench_seconds(77));
    CHECK_EQ_MEM(test, cal_bench_payload(0), sizeof core, &core, sizeof core);
    CHECK_EQ_I64(test, bench_put_text(CALENDAR_PUT_NAME, 1, "Invented Night"), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_NAMED));
    CHECK_EQ_I64(test, bench_put_text(CALENDAR_PUT_SLUG, 1, "Invented Night"), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SLUGGED));
    CHECK_EQ_STR(test, bench_entry(1)->name, "Invented Night");
}

static void t_identical_second_import_emits_nothing(ctest_t *test) {
    CHECK(test, open_with_brand_one());
    CHECK_EQ_U64(test, import_one_full_event(3, "Repeat Night"), 4);
    CHECK_EQ_U64(test, import_one_full_event(3, "Repeat Night"), 0);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 1);
}

static void t_changed_field_emits_exactly_that_fact(ctest_t *test) {
    calendar_put_event core = bench_core(3, 1000, 2500, 2);
    CHECK(test, open_with_brand_one());
    CHECK_EQ_U64(test, import_one_full_event(3, "Old Name"), 4);
    CHECK_EQ_U64(test, import_one_full_event(3, "New Name"), 1);
    CHECK_EQ_STR(test, bench_entry(3)->name, "New Name");
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK_EQ_I64(test, bench_entry(3)->core.end_utc, 2500);
    CHECK_EQ_I64(test, bench_put_brand(2, "Second Brand", "https://other.example/e/"), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_BRAND_SET));
}

static void t_brand_out_of_range_or_unset_is_bad_brand(ctest_t *test) {
    calendar_put_event zero = bench_core(1, 0, 1, 0), nine = bench_core(1, 0, 1, 9), unset = bench_core(1, 0, 1, 2);
    calendar_put_event coorganizer = bench_core(1, 0, 1, 1);
    uint8_t nobody[16] = {0};
    uint8_t nine_id[16] = {9};
    coorganizer.extra_brands = 0x04;
    CHECK(test, open_with_brand_one());
    CHECK_EQ_I64(test, bench_put_event(&zero), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_BRAND, zero.event_id));
    CHECK_EQ_I64(test, bench_put_event(&nine), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_BRAND, nine.event_id));
    CHECK_EQ_I64(test, bench_put_event(&unset), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_BRAND, unset.event_id));
    CHECK_EQ_I64(test, bench_put_event(&coorganizer), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_BRAND, coorganizer.event_id));
    CHECK_EQ_I64(test, bench_put_brand(0, "Zero", ""), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_BRAND, nobody));
    CHECK_EQ_I64(test, bench_put_brand(9, "Nine", ""), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_BRAND, nine_id));
    CHECK_EQ_U64(test, bench_calendar()->n_events, 0);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 6);
}

static void t_end_before_start_is_bad_time(ctest_t *test) {
    calendar_put_event bad = bench_core(1, 2000, 1999, 1), instant = bench_core(2, 2000, 2000, 1);
    CHECK(test, open_with_brand_one());
    CHECK_EQ_I64(test, bench_put_event(&bad), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TIME, bad.event_id));
    CHECK_EQ_I64(test, bench_put_event(&instant), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
}

static bool direct_rejects_text(const calendar_put_event *core) {
    const direct_sink *sink;
    direct_call call = {.kind = CALENDAR_PUT_EVENT, .payload = core, .payload_bytes = sizeof *core,
                        .calendar = bench_calendar()};
    sink = cal_direct_run(&call);
    return sink->commits == 1 && sink->kinds[0] == CALENDAR_REJECTED &&
           sink->bytes[0][offsetof(calendar_rejected, reason)] == CALENDAR_REJECTED_BAD_TEXT;
}

static void t_malformed_core_bytes_are_bad_text(ctest_t *test) {
    calendar_put_event reserved = bench_core(1, 0, 1, 1), status = reserved, kind = reserved, flags = reserved;
    calendar_put_event fine = reserved;
    CHECK(test, open_with_brand_one());
    reserved.reserved[2] = 1;
    status.status = 5;
    kind.kind = 4;
    flags.flags = 0x02;
    fine.status = 4;
    fine.kind = 3;
    fine.flags = 0x01;
    CHECK(test, direct_rejects_text(&reserved));
    CHECK_EQ_I64(test, bench_put_event(&status), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, status.event_id));
    CHECK_EQ_I64(test, bench_put_event(&kind), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, kind.event_id));
    CHECK_EQ_I64(test, bench_put_event(&flags), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, flags.event_id));
    CHECK_EQ_I64(test, bench_put_event(&fine), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
}

static bool name_rejected(const uint8_t *bytes, uint32_t count) {
    uint8_t identity[16];
    cal_bench_id(identity, 1);
    if (bench_put_text_bytes(CALENDAR_PUT_NAME, 1, bytes, count) != EVTEST_OK) return false;
    return bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, identity);
}

static void t_invalid_utf8_or_bytes_after_nul_are_bad_text(ctest_t *test) {
    static const uint8_t lone[] = {'a', 0xFF}, overlong[] = {0xC0, 0xAF}, surrogate[] = {0xED, 0xA0, 0x80};
    static const uint8_t above[] = {0xF4, 0x90, 0x80, 0x80}, cut[] = {0xE2, 0x82}, after[] = {'a', 0, 'b'};
    CHECK(test, open_with_brand_one());
    CHECK(test, name_rejected(lone, sizeof lone));
    CHECK(test, name_rejected(overlong, sizeof overlong));
    CHECK(test, name_rejected(surrogate, sizeof surrogate));
    CHECK(test, name_rejected(above, sizeof above));
    CHECK(test, name_rejected(cut, sizeof cut));
    CHECK(test, name_rejected(after, sizeof after));
    CHECK_EQ_U64(test, bench_calendar()->n_events, 0);
}

static bool name_stored(const uint8_t *bytes, uint32_t count) {
    if (bench_put_text_bytes(CALENDAR_PUT_NAME, 1, bytes, count) != EVTEST_OK) return false;
    return cal_bench_only_kind(CALENDAR_EVENT_NAMED);
}

static void t_multibyte_and_unterminated_full_text_are_accepted(ctest_t *test) {
    static const uint8_t mixed[] = {'C', 'a', 'f', 0xC3, 0xA9, ' ', 0xE2, 0x82, 0xAC, ' ', 0xF0, 0x9F, 0x8E, 0xB5};
    uint8_t full[VENUE_CALENDAR_TEXT];
    uint8_t cut_at_end[VENUE_CALENDAR_TEXT];
    CHECK(test, open_with_brand_one());
    memset(full, 'z', sizeof full);
    memcpy(cut_at_end, full, sizeof full);
    cut_at_end[VENUE_CALENDAR_TEXT - 1] = 0xC3;
    CHECK(test, name_stored(mixed, sizeof mixed));
    CHECK(test, name_stored(full, sizeof full));
    CHECK(test, name_rejected(cut_at_end, sizeof cut_at_end));
}

static void t_malformed_brand_bytes_are_bad_text(ctest_t *test) {
    calendar_put_brand head = {.brand = 3, .name_bytes = CAP_NAME, .url_bytes = CAP_URL};
    char tail[CAP_NAME + CAP_URL] = "Third";
    uint8_t subject[16] = {3};
    const direct_sink *sink;
    calendar_put_brand reserved = {.brand = 3};
    direct_call call = {.kind = CALENDAR_PUT_BRAND, .payload = &reserved, .payload_bytes = sizeof reserved,
                        .calendar = bench_calendar()};
    CHECK(test, open_with_brand_one());
    reserved.reserved[0] = 1;
    sink = cal_direct_run(&call);
    CHECK(test, sink->commits == 1 && sink->kinds[0] == CALENDAR_REJECTED && sink->bytes[0][0] == 3);
    CHECK_EQ_U64(test, sink->bytes[0][offsetof(calendar_rejected, reason)], CALENDAR_REJECTED_BAD_TEXT);
    tail[CAP_NAME - 1] = 'x';
    CHECK_EQ_I64(test, bench_put_brand_of(&head, tail, sizeof tail), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, subject));
    memset(tail, 0, sizeof tail);
    tail[CAP_NAME] = (char)0xFE;
    CHECK_EQ_I64(test, bench_put_brand_of(&head, tail, sizeof tail), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, subject));
    CHECK_EQ_U64(test, bench_calendar()->brands[2].brand, 0);
}

CTEST_SUITE("cal_react",
    {"first_import_emits_one_fact_per_command", t_first_import_emits_one_fact_per_command},
    {"identical_second_import_emits_nothing", t_identical_second_import_emits_nothing},
    {"changed_field_emits_exactly_that_fact", t_changed_field_emits_exactly_that_fact},
    {"brand_out_of_range_or_unset_is_bad_brand", t_brand_out_of_range_or_unset_is_bad_brand},
    {"end_before_start_is_bad_time", t_end_before_start_is_bad_time},
    {"malformed_core_bytes_are_bad_text", t_malformed_core_bytes_are_bad_text},
    {"invalid_utf8_or_bytes_after_nul_are_bad_text", t_invalid_utf8_or_bytes_after_nul_are_bad_text},
    {"multibyte_and_unterminated_full_text_are_accepted", t_multibyte_and_unterminated_full_text_are_accepted},
    {"malformed_brand_bytes_are_bad_text", t_malformed_brand_bytes_are_bad_text})
