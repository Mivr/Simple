#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"
#include "tools/convert/front/tests/front_build.h"
#include "tools/convert/front/tests/front_kit.h"

static convert_report report;

static void stops_with(ctest_t *test, convert_rc expected, const char *field, uint64_t value) {
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), expected);
    CHECK(test, report.field != NULL && strcmp(report.field, field) == 0);
    CHECK_EQ_U64(test, report.value, value);
}

static void log_opened_with(const old_notify_opened_t *old) {
    convert_front_kit_log(OLD_NOTIFY_OPENED, 0, old, sizeof *old);
}

static old_notify_opened_t good_opened(void) {
    old_notify_opened_t old;
    memset(&old, 0, sizeof old);
    old.raised_utc = BUILD_NOW;
    build_subject(BUILD_MONEY_KIND, 1, old.subject);
    memcpy(old.title, "Month open", 10);
    old.night = 20000;
    old.kind = BUILD_MONEY_KIND;
    return old;
}

static void t_an_opened_with_a_reserved_word_stops(ctest_t *test) {
    old_notify_opened_t old = good_opened();
    old.reserved = 3;
    CHECK(test, convert_front_kit_reset());
    log_opened_with(&old);
    stops_with(test, CONVERT_MAPPING, "reserved", 3);
    CHECK_EQ_U64(test, report.kind, NOTIFY_OPENED);
}

static void t_an_opened_of_an_unknown_kind_stops(ctest_t *test) {
    old_notify_opened_t old = good_opened();
    old.kind = 0x0604;
    CHECK(test, convert_front_kit_reset());
    log_opened_with(&old);
    stops_with(test, CONVERT_MAPPING, "kind", 0x0604);
    old.kind = 0x0D02;
    CHECK(test, convert_front_kit_reset());
    log_opened_with(&old);
    stops_with(test, CONVERT_MAPPING, "kind", 0x0D02);
}

static old_notify_opened_t viva_failing(uint8_t adapter, int32_t night) {
    old_notify_opened_t old = good_opened();
    uint32_t bits = (uint32_t)night;
    memset(old.subject, 0, sizeof old.subject);
    old.subject[0] = adapter;
    for (uint32_t index = 0; index < 4; index++) old.subject[4 + index] = (uint8_t)(bits >> (8 * index));
    memset(old.title, 0, sizeof old.title);
    memcpy(old.title, "Viva sync failing", 17);
    old.kind = 0x0D01;
    old.night = night;
    return old;
}

static void log_viva_nights(uint32_t nights) {
    for (uint32_t night = 0; night < nights; night++) {
        old_notify_opened_t old = viva_failing(4, 20000 + (int32_t)night);
        log_opened_with(&old);
    }
}

static void t_sixty_four_viva_failing_nights_convert(ctest_t *test) {
    old_notify_opened_t again = viva_failing(4, 20000);
    old_notify_opened_t other = viva_failing(2, 30000);
    old_notify_opened_t longer = viva_failing(4, 40000);
    old_notify_opened_t money = viva_failing(4, 50000);
    longer.subject[8] = 1;
    money.kind = BUILD_MONEY_KIND;
    CHECK(test, convert_front_kit_reset());
    log_viva_nights(64);
    log_opened_with(&again);
    log_opened_with(&other);
    log_opened_with(&longer);
    log_opened_with(&money);
    const viva_sync_sync *sync;
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, convert_front_kit_front.viva_count, 64);
    sync = convert_front_kit_state(CLUB_OUTSIDE, "viva.sync");
    CHECK(test, sync != NULL);
    if (sync == NULL) return;
    CHECK_EQ_U64(test, sync->n_raised, 64);
    CHECK_EQ_U64(test, sync->n_ignored, 2);
    for (int32_t night = 20000; night < 20064; night++) CHECK(test, viva_sync_raised(sync, night));
}

static void t_a_sixty_fifth_viva_failing_night_stops(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    log_viva_nights(65);
    stops_with(test, CONVERT_MAPPING, "viva_failing_nights", 65);
    CHECK_EQ_U64(test, report.kind, NOTIFY_OPENED);
    CHECK_EQ_U64(test, convert_front_kit_front.viva_count, 64);
}

static void t_an_opened_with_a_zero_subject_stops(ctest_t *test) {
    old_notify_opened_t old = good_opened();
    memset(old.subject, 0, sizeof old.subject);
    CHECK(test, convert_front_kit_reset());
    log_opened_with(&old);
    stops_with(test, CONVERT_MAPPING, "subject", 0);
}

static void t_a_bad_title_stops(ctest_t *test) {
    old_notify_opened_t old = good_opened();
    CHECK(test, convert_front_kit_reset());
    memset(old.title, 0, sizeof old.title);
    log_opened_with(&old);
    stops_with(test, CONVERT_MAPPING, "title", 0);
    old = good_opened();
    old.title[3] = 0x07;
    CHECK(test, convert_front_kit_reset());
    log_opened_with(&old);
    stops_with(test, CONVERT_MAPPING, "title", 10);
    old = good_opened();
    old.title[2] = (char)0xC3;
    old.title[3] = 'a';
    CHECK(test, convert_front_kit_reset());
    log_opened_with(&old);
    stops_with(test, CONVERT_MAPPING, "title", 10);
}

static void t_text_after_the_first_zero_of_a_title_stops(ctest_t *test) {
    old_notify_opened_t old = good_opened();
    old.title[20] = 'z';
    CHECK(test, convert_front_kit_reset());
    log_opened_with(&old);
    stops_with(test, CONVERT_MAPPING, "title", 10);
}

static void t_a_title_of_two_byte_letters_converts(ctest_t *test) {
    old_notify_opened_t old = good_opened();
    memset(old.title, 0, sizeof old.title);
    memcpy(old.title, "\xD0\x9C\xD0\xB5\xD1\x81\xD0\xB5\xD1\x86", 10);
    CHECK(test, convert_front_kit_reset());
    log_opened_with(&old);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_OK);
    CHECK(test, convert_front_kit_read() > 0);
}

static void t_a_negative_night_stops_with_its_field_and_value(ctest_t *test) {
    old_notify_opened_t old = good_opened();
    old.night = -2;
    CHECK(test, convert_front_kit_reset());
    log_opened_with(&old);
    stops_with(test, CONVERT_RANGE, "night", (uint32_t)-2);
    CHECK_EQ_U64(test, report.kind, NOTIFY_OPENED);
}

static void t_a_stamp_out_of_range_stops_with_the_stamp(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    spec.raised = INT64_MAX;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_TIME);
    CHECK_EQ_U64(test, report.value, (uint64_t)INT64_MAX);
}

static void t_a_record_of_another_version_stops_unmapped(ctest_t *test) {
    old_notify_opened_t old = good_opened();
    kit_old record = {OLD_NOTIFY_OPENED, 2, 0, &old, sizeof old};
    CHECK(test, convert_front_kit_reset());
    convert_front_kit_log_raw(&record);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_UNMAPPED);
    CHECK_EQ_U64(test, report.old_type, OLD_NOTIFY_OPENED);
}

static void t_a_byte_past_the_old_payload_stops(ctest_t *test) {
    unsigned char payload[sizeof(old_notify_done_t) + 1] = {0};
    payload[0] = 1;
    payload[4] = 1;
    payload[sizeof payload - 1u] = 1;
    CHECK(test, convert_front_kit_reset());
    convert_front_kit_log(OLD_NOTIFY_DONE, 0, payload, sizeof payload);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_MAPPING);
}

CTEST_SUITE("front_stops", {"sixty_four_viva_failing_nights_convert", t_sixty_four_viva_failing_nights_convert},
            {"a_sixty_fifth_viva_failing_night_stops", t_a_sixty_fifth_viva_failing_night_stops},
            {"an_opened_with_a_reserved_word_stops", t_an_opened_with_a_reserved_word_stops},
            {"an_opened_of_an_unknown_kind_stops", t_an_opened_of_an_unknown_kind_stops},
            {"an_opened_with_a_zero_subject_stops", t_an_opened_with_a_zero_subject_stops},
            {"a_bad_title_stops", t_a_bad_title_stops},
            {"text_after_the_first_zero_of_a_title_stops", t_text_after_the_first_zero_of_a_title_stops},
            {"a_title_of_two_byte_letters_converts", t_a_title_of_two_byte_letters_converts},
            {"a_negative_night_stops_with_its_field_and_value", t_a_negative_night_stops_with_its_field_and_value},
            {"a_stamp_out_of_range_stops_with_the_stamp", t_a_stamp_out_of_range_stops_with_the_stamp},
            {"a_record_of_another_version_stops_unmapped", t_a_record_of_another_version_stops_unmapped},
            {"a_byte_past_the_old_payload_stops", t_a_byte_past_the_old_payload_stops})
