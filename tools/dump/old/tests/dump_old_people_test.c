#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

static dump_old_rc print_people(void) {
    dump_old_writer *writer = fx_writer();
    dump_old_people(writer);
    return dump_old_status(writer);
}

static void t_an_empty_people_state_dumps_its_counts_only(ctest_t *test) {
    dump_old_fx_reset();
    CHECK_EQ_I64(test, print_people(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), "people.counts people=0 rejected=0");
}

static void t_one_line_per_person_in_the_order_of_the_id(ctest_t *test) {
    dump_old_fx_reset();
    fx_person(1, "Ana Example", "ana@example.com");
    fx_person(2, "Boris Example", "boris@example.com");
    fx_person(3, "Vera Example", "vera@example.com");
    print_people();
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 4);
    CHECK_EQ_STR(test, fx_line(0), "people.person id=1 active=1 name=\"Ana Example\" email=\"ana@example.com\"");
    CHECK_EQ_STR(test, fx_line(1), "people.person id=2 active=1 name=\"Boris Example\" email=\"boris@example.com\"");
    CHECK_EQ_STR(test, fx_line(2), "people.person id=3 active=1 name=\"Vera Example\" email=\"vera@example.com\"");
    CHECK_EQ_STR(test, fx_line(3), "people.counts people=3 rejected=0");
}

static void t_a_removed_person_stays_listed_as_not_active(ctest_t *test) {
    dump_old_fx_reset();
    fx_person(1, "Ana Example", "ana@example.com");
    fx_person(2, "Boris Example", "boris@example.com");
    fx_remove_person(1);
    print_people();
    CHECK(test, fx_has("people.person id=1 active=0 name=\"Ana Example\" email=\"ana@example.com\""));
    CHECK(test, fx_has("people.person id=2 active=1 name=\"Boris Example\" email=\"boris@example.com\""));
}

static void t_a_new_name_replaces_the_old_one(ctest_t *test) {
    dump_old_fx_reset();
    fx_person(1, "Ana Example", "ana@example.com");
    fx_rename_person(1, "Ana Renamed");
    print_people();
    CHECK(test, fx_has("people.person id=1 active=1 name=\"Ana Renamed\" email=\"ana@example.com\""));
}

static void t_rejected_facts_and_unknown_people_are_counted(ctest_t *test) {
    dump_old_fx_reset();
    fx_person(1, "Ana Example", "ana@example.com");
    fx_people_rejected(9);
    fx_rename_person(9, "Nobody Example");
    fx_remove_person(8);
    print_people();
    CHECK_EQ_U64(test, fx_count("people.person "), 1);
    CHECK_EQ_STR(test, fx_line(1), "people.counts people=1 rejected=3");
}

static void t_a_name_in_utf8_is_escaped_byte_by_byte(ctest_t *test) {
    dump_old_fx_reset();
    fx_person(1, "\xd0\x90\xd0\xbd\xd0\xb0", "ana@example.com");
    print_people();
    CHECK_EQ_STR(test, fx_line(0), "people.person id=1 active=1 name=\"\\xd0\\x90\\xd0\\xbd\\xd0\\xb0\" email=\"ana@example.com\"");
}

static void t_a_full_name_of_64_bytes_is_printed_whole(ctest_t *test) {
    char name[65];
    memset(name, 'n', 64);
    name[64] = '\0';
    dump_old_fx_reset();
    fx_person(1, name, "ana@example.com");
    print_people();
    CHECK_EQ_U64(test, strlen(fx_line(0)), strlen("people.person id=1 active=1 name=\"\" email=\"ana@example.com\"") + 64u);
}

static void t_a_missing_people_slice_fails_the_dump(ctest_t *test) {
    dump_old_fx_reset();
    fx_forget_slice(CLUB_SLICE_PEOPLE);
    CHECK_EQ_I64(test, print_people(), DUMP_OLD_SLICE);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

CTEST_SUITE("dump_old_people", {"an_empty_people_state_dumps_its_counts_only", t_an_empty_people_state_dumps_its_counts_only},
            {"one_line_per_person_in_the_order_of_the_id", t_one_line_per_person_in_the_order_of_the_id},
            {"a_removed_person_stays_listed_as_not_active", t_a_removed_person_stays_listed_as_not_active},
            {"a_new_name_replaces_the_old_one", t_a_new_name_replaces_the_old_one},
            {"rejected_facts_and_unknown_people_are_counted", t_rejected_facts_and_unknown_people_are_counted},
            {"a_name_in_utf8_is_escaped_byte_by_byte", t_a_name_in_utf8_is_escaped_byte_by_byte},
            {"a_full_name_of_64_bytes_is_printed_whole", t_a_full_name_of_64_bytes_is_printed_whole},
            {"a_missing_people_slice_fails_the_dump", t_a_missing_people_slice_fails_the_dump})
