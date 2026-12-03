#include "ctest/ctest.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/parity/new/tests/newkit.h"
#include "tools/parity/new/tests/seedlog.h"

static const char seeded_case[] =
    "case seeded\n"
    "at 1760000000\n"
    "call token:caller01 people.list {}\n"
    "call token:caller02 people.add {\"name\":\"Cy Example\"}\n";

static void write_seed(void) {
    seedlog_people();
}

static void t_starts_from_a_converted_seed(ctest_t *test) {
    write_seed();
    CHECK(test, newkit_fresh_files());
    newkit_prepare();
    CHECK_EQ_I64(test, parity_new_seed(newkit_runner(), newkit_old_files(), newkit_old_name()), PARITY_NEW_OK);
    CHECK(test, newkit_file_bytes() > 0);
    CHECK_EQ_I64(test, newkit_run_again(seeded_case), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(1), "1 0 Active people: 2.\\nperson 1: Seed One; email caller01@example.org; active\\n"
                                       "person 2: Seed Two; email two@example.org; active\\n");
    CHECK(test, newkit_line_holds(2, "person 4: Cy Example; no email; active"));
}

static void t_a_seed_is_converted_once(ctest_t *test) {
    write_seed();
    CHECK(test, newkit_fresh_files());
    newkit_prepare();
    CHECK_EQ_I64(test, parity_new_seed(newkit_runner(), newkit_old_files(), newkit_old_name()), PARITY_NEW_OK);
    CHECK_EQ_I64(test, parity_new_seed(newkit_runner(), newkit_old_files(), newkit_old_name()), PARITY_NEW_E_SEED);
    CHECK_EQ_I64(test, newkit_runner()->seeder.report.result, CONVERT_EXISTS);
}

static void t_a_damaged_seed_is_refused(ctest_t *test) {
    write_seed();
    seedlog_text(OLD_PEOPLE_ADD, 3, "Command");
    CHECK(test, newkit_fresh_files());
    newkit_prepare();
    CHECK_EQ_I64(test, parity_new_seed(newkit_runner(), newkit_old_files(), newkit_old_name()), PARITY_NEW_E_SEED);
    CHECK_EQ_I64(test, newkit_runner()->seeder.report.result, CONVERT_UNMAPPED);
    CHECK_EQ_U64(test, newkit_file_bytes(), 0);
    CHECK_EQ_I64(test, parity_new_seed(NULL, newkit_old_files(), newkit_old_name()), PARITY_NEW_E_ARG);
    CHECK_EQ_I64(test, parity_new_seed(newkit_runner(), (ports_kfs_t){NULL, NULL}, newkit_old_name()), PARITY_NEW_E_ARG);
}

static void write_seed_with_notices(void) {
    uint32_t corr;
    seedlog_start();
    seedlog_notify();
    seedlog_text(OLD_PEOPLE_ADDED, 1, "Seed One");
    seedlog_text(OLD_PEOPLE_EMAIL_SET, 1, "caller01@example.org");
    seedlog_notify();
    corr = seedlog_called(1, 1755000000);
    seedlog_text_in(OLD_PEOPLE_ADDED, corr, 2, "Seed Two");
    seedlog_text_in(OLD_PEOPLE_EMAIL_SET, corr, 2, "two@example.org");
}

static void t_drops_the_old_notify_record_before_converting(ctest_t *test) {
    write_seed_with_notices();
    CHECK(test, newkit_fresh_files());
    newkit_prepare();
    CHECK_EQ_I64(test, parity_new_seed(newkit_runner(), newkit_old_files(), newkit_old_name()), PARITY_NEW_OK);
    CHECK_EQ_U64(test, newkit_runner()->seeder.filter.dropped, 2);
    CHECK_EQ_U64(test, newkit_runner()->seeder.report.old_records, 5);
    CHECK_EQ_I64(test, newkit_run_again(seeded_case), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(1), "1 0 Active people: 2.\\nperson 1: Seed One; email caller01@example.org; active\\n"
                                       "person 2: Seed Two; email two@example.org; active\\n");
}

static void t_another_unmapped_kind_still_stops(ctest_t *test) {
    write_seed_with_notices();
    seedlog_record(SEEDLOG_NOTIFY_NEXT, 0, "x", 1);
    CHECK(test, newkit_fresh_files());
    newkit_prepare();
    CHECK_EQ_I64(test, parity_new_seed(newkit_runner(), newkit_old_files(), newkit_old_name()), PARITY_NEW_E_SEED);
    CHECK_EQ_I64(test, newkit_runner()->seeder.report.result, CONVERT_UNMAPPED);
    CHECK_EQ_U64(test, newkit_runner()->seeder.report.old_type, SEEDLOG_NOTIFY_NEXT);
    CHECK_EQ_U64(test, newkit_runner()->seeder.filter.dropped, 2);
    CHECK_EQ_U64(test, newkit_file_bytes(), 0);
}

static void t_a_damaged_record_after_a_notice_still_stops(ctest_t *test) {
    write_seed_with_notices();
    seedlog_damage(2);
    CHECK(test, newkit_fresh_files());
    newkit_prepare();
    CHECK_EQ_I64(test, parity_new_seed(newkit_runner(), newkit_old_files(), newkit_old_name()), PARITY_NEW_E_SEED);
    CHECK_EQ_I64(test, newkit_runner()->seeder.report.result, CONVERT_OLD_CORRUPT);
    CHECK_EQ_U64(test, newkit_runner()->seeder.filter.dropped, 1);
    CHECK_EQ_U64(test, newkit_file_bytes(), 0);
}

CTEST_SUITE("new_seed",
            {"starts_from_a_converted_seed", t_starts_from_a_converted_seed},
            {"a_seed_is_converted_once", t_a_seed_is_converted_once},
            {"a_damaged_seed_is_refused", t_a_damaged_seed_is_refused},
            {"drops_the_old_notify_record_before_converting", t_drops_the_old_notify_record_before_converting},
            {"another_unmapped_kind_still_stops", t_another_unmapped_kind_still_stops},
            {"a_damaged_record_after_a_notice_still_stops", t_a_damaged_record_after_a_notice_still_stops})
