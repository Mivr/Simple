#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "tools/convert/front/tests/front_build.h"
#include "tools/convert/front/tests/front_kit.h"

static convert_report report;

static bool converted(ctest_t *test) {
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_OK);
    return convert_front_kit_read() > 0;
}

static void check_routes_out(ctest_t *test) {
    CHECK_EQ_U64(test, report.deliveries, 3);
    CHECK_EQ_U64(test, convert_front_kit_count(RAWFILE_RECEIVED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_OPENED), 1);
    CHECK_EQ_U64(test, convert_front_kit_count(RAWFILE_RECEIVED, CLUB_MONEY, MONEY_FOREIGN_NOTIFY_OPENED), 1);
    CHECK_EQ_U64(test, convert_front_kit_count(RAWFILE_RECEIVED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_NOTIFY_OPENED), 1);
}

static const labourwatch_raises *raises_of(ctest_t *test) {
    const labourwatch_raises *raises = convert_front_kit_state(CLUB_VENUE, "staff.labourwatch_raises");
    CHECK(test, raises != NULL);
    return raises;
}

static bool pair_raised(const labourwatch_raises *raises, uint16_t kind, uint8_t seed) {
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    build_subject(kind, seed, subject);
    return labourwatch_raised(raises, kind, subject);
}

static void t_opened_is_delivered_to_the_raiser(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_LABOUR_KIND, 1);
    const labourwatch_raises *raises;
    int origin;
    int delivery;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    CHECK(test, converted(test));
    origin = convert_front_kit_find(RAWFILE_EVENT, CLUB_FRONT, NOTIFY_OPENED, 0);
    delivery = convert_front_kit_find(RAWFILE_RECEIVED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_OPENED, 0);
    CHECK(test, origin >= 0 && delivery >= 0);
    check_routes_out(test);
    if (origin < 0 || delivery < 0) return;
    CHECK(test, convert_front_kit_records[delivery].group > convert_front_kit_records[origin].group);
    CHECK_EQ_U64(test, convert_front_kit_records[delivery].bytes, convert_front_kit_records[origin].bytes);
    CHECK_EQ_MEM(test, convert_front_kit_records[delivery].copy, convert_front_kit_records[origin].bytes, convert_front_kit_records[origin].copy,
            convert_front_kit_records[origin].bytes);
    CHECK_EQ_I64(test, convert_front_kit_records[delivery].head.time_us, convert_front_kit_records[origin].head.time_us);
    raises = raises_of(test);
    if (raises == NULL) return;
    CHECK(test, pair_raised(raises, BUILD_LABOUR_KIND, 1));
    CHECK_EQ_U64(test, labourwatch_raised_count(raises), 1);
}

static void t_a_converted_pair_is_raised_and_an_unconverted_one_is_not(ctest_t *test) {
    build_opened first = build_opened_of(BUILD_LABOUR_KIND, 1);
    build_opened second = build_opened_of(0x0602, 2);
    build_opened third = build_opened_of(0x0603, 3);
    const labourwatch_raises *raises;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &first);
    build_log_opened(0, &second);
    build_log_opened(0, &third);
    CHECK(test, converted(test));
    raises = raises_of(test);
    if (raises == NULL) return;
    CHECK_EQ_U64(test, labourwatch_raised_count(raises), 3);
    CHECK(test, pair_raised(raises, BUILD_LABOUR_KIND, 1));
    CHECK(test, pair_raised(raises, 0x0602, 2));
    CHECK(test, pair_raised(raises, 0x0603, 3));
    CHECK(test, !pair_raised(raises, BUILD_LABOUR_KIND, 2));
    CHECK(test, !pair_raised(raises, 0x0603, 1));
}

static void t_a_done_notification_is_still_raised(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_LABOUR_KIND, 4);
    const labourwatch_raises *raises;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    build_log_done(0, 1, 0, BUILD_NOW + 100);
    CHECK(test, converted(test));
    raises = raises_of(test);
    if (raises == NULL) return;
    CHECK(test, pair_raised(raises, BUILD_LABOUR_KIND, 4));
    check_routes_out(test);
}

static void t_a_pair_of_another_raiser_is_delivered_and_not_raised_here(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    const labourwatch_raises *raises;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    CHECK(test, converted(test));
    CHECK_EQ_U64(test, convert_front_kit_count(RAWFILE_RECEIVED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_OPENED), 1);
    raises = raises_of(test);
    if (raises == NULL) return;
    CHECK_EQ_U64(test, labourwatch_raised_count(raises), 0);
}

static void t_done_and_refused_are_not_delivered(ctest_t *test) {
    CHECK(test, convert_front_kit_reset());
    build_log_done(0, 1, 0, BUILD_NOW);
    build_log_rejected(0, 2, OLD_NOTIFY_MARK_DONE, NOTIFY_REJECT_UNKNOWN);
    CHECK(test, converted(test));
    CHECK_EQ_U64(test, report.deliveries, 0);
    CHECK_EQ_U64(test, convert_front_kit_count(RAWFILE_RECEIVED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_OPENED), 0);
    CHECK_EQ_U64(test, convert_front_kit_count(RAWFILE_RECEIVED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_REJECTED), 0);
}

static void t_a_duplicate_opened_leaves_one_raised_pair(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_LABOUR_KIND, 6);
    const labourwatch_raises *raises;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    build_log_opened(0, &spec);
    CHECK(test, converted(test));
    raises = raises_of(test);
    if (raises == NULL) return;
    CHECK_EQ_U64(test, labourwatch_raised_count(raises), 1);
}

static void t_a_call_group_delivers_in_a_later_group(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_LABOUR_KIND, 7);
    uint32_t corr;
    int origin;
    int delivery;
    CHECK(test, convert_front_kit_reset());
    corr = convert_front_kit_log_called(BUILD_PERSON, BUILD_NOW);
    build_log_opened(corr, &spec);
    CHECK(test, converted(test));
    origin = convert_front_kit_find(RAWFILE_EVENT, CLUB_FRONT, NOTIFY_OPENED, 0);
    delivery = convert_front_kit_find(RAWFILE_RECEIVED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_OPENED, 0);
    CHECK(test, origin >= 0 && delivery >= 0);
    if (origin >= 0 && delivery >= 0) CHECK(test, convert_front_kit_records[delivery].group > convert_front_kit_records[origin].group);
}

CTEST_SUITE("front_delivery", {"opened_is_delivered_to_the_raiser", t_opened_is_delivered_to_the_raiser},
            {"a_converted_pair_is_raised_and_an_unconverted_one_is_not", t_a_converted_pair_is_raised_and_an_unconverted_one_is_not},
            {"a_done_notification_is_still_raised", t_a_done_notification_is_still_raised},
            {"a_pair_of_another_raiser_is_delivered_and_not_raised_here", t_a_pair_of_another_raiser_is_delivered_and_not_raised_here},
            {"done_and_refused_are_not_delivered", t_done_and_refused_are_not_delivered},
            {"a_duplicate_opened_leaves_one_raised_pair", t_a_duplicate_opened_leaves_one_raised_pair},
            {"a_call_group_delivers_in_a_later_group", t_a_call_group_delivers_in_a_later_group})
