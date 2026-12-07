#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

static char controls[40];

static void fill_controls(void) {
    for (unsigned byte = 1; byte < 32; byte++) controls[byte - 1] = (char)byte;
    controls[31] = '\0';
}

static bool odd_record(void) {
    view_bench_row odd = view_bench_ana();
    fill_controls();
    odd.table = "a\tb";
    odd.text[0] = "x\x01y\x1fz \x7f\xc3\xa9\xff";
    odd.text[1] = controls;
    odd.text[3] = "line\none\r\ntwo";
    return reserve_view_bench_standard() && view_bench_put(&odd);
}

static void t_user_texts_are_written_as_resvtool_wrote_them(ctest_t *test) {
    CHECK(test, odd_record());
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has("table: a b\n"));
    CHECK(test, view_bench_has("name: x y z \x7f\xc3\xa9\xff\n"));
    CHECK(test, view_bench_has("notes: line one  two\n"));
    CHECK(test, view_bench_has("phone:                                \n"));
    CHECK(test, !view_bench_has("\x01"));
    CHECK(test, !view_bench_has("\x1f"));
    CHECK(test, !view_bench_has("\t"));
}

static void t_a_listed_name_is_written_the_same_way(ctest_t *test) {
    reservations_answered answered = view_bench_list_event(VB_WINTER, false, 0);
    bool is_error = true;
    CHECK(test, odd_record());
    CHECK(test, view_bench_shows(&answered, &is_error));
    CHECK(test, !is_error);
    CHECK(test, view_bench_has(" | table a b | party 4 | x y z \x7f\xc3\xa9\xff | active | in sync\n"));
}

static void t_an_empty_text_is_a_dash(ctest_t *test) {
    view_bench_row bare = view_bench_row_of(7, VB_WINTER, "b-1", 1200);
    bare.party = 2;
    CHECK(test, reserve_view_bench_standard());
    CHECK(test, view_bench_put(&bare));
    CHECK(test, view_bench_get_of(7));
    CHECK(test, view_bench_has("name: -\nphone: -\nemail: -\nlanguage: en\nnotes: -\n"));
}

static void t_names_of_events_and_people_are_written_the_same_way(ctest_t *test) {
    view_bench_row row = view_bench_ana();
    view_bench_change change = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_PARTY, 4);
    CHECK(test, reserve_view_bench_open());
    CHECK(test, view_bench_event(VB_WINTER, VB_OPENING, VB_OPENING + VB_HOUR, "Win\x02ter\tOpen"));
    CHECK(test, reserve_view_bench_person(4, "Pe\x03ter\tEx"));
    CHECK(test, view_bench_put(&row));
    change.party = 3;
    CHECK_EQ_U64(test, view_bench_request(&change), 1);
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has("\"Win ter Open\", starts 2026-12-05 22:00\n"));
    CHECK(test, view_bench_has(" | Pe ter Ex | update party | waiting\n"));
}

static void t_a_failure_reason_is_written_the_same_way(ctest_t *test) {
    view_bench_change change = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_PARTY, VB_MIRA);
    view_bench_row row = view_bench_ana();
    CHECK(test, reserve_view_bench_standard());
    CHECK(test, view_bench_put(&row));
    change.party = 3;
    CHECK_EQ_U64(test, view_bench_request(&change), 1);
    CHECK(test, view_bench_fail(1, "site\tsaid\nno"));
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has("| update party | failed: site said no\n"));
}

static void t_an_argument_text_is_written_as_it_came(ctest_t *test) {
    reservations_answered answered = reserve_view_bench_answered(RESERVATIONS_TOOL_BOOK, RESERVATIONS_OUTCOME_BAD_ARGUMENTS, 0);
    view_bench_reply reply = {.is_error = true, .text = "unknown argument a\tb\x7f\xc3\xa9\n"};
    CHECK(test, reserve_view_bench_standard());
    CHECK(test, reserve_view_bench_reply_is(&answered, "unknown argument a\tb\x7f\xc3\xa9", &reply));
}

CTEST_SUITE("reservations_view_text",
            {"user_texts_are_written_as_resvtool_wrote_them", t_user_texts_are_written_as_resvtool_wrote_them},
            {"a_listed_name_is_written_the_same_way", t_a_listed_name_is_written_the_same_way},
            {"an_empty_text_is_a_dash", t_an_empty_text_is_a_dash},
            {"names_of_events_and_people_are_written_the_same_way", t_names_of_events_and_people_are_written_the_same_way},
            {"a_failure_reason_is_written_the_same_way", t_a_failure_reason_is_written_the_same_way},
            {"an_argument_text_is_written_as_it_came", t_an_argument_text_is_written_as_it_came})

