#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static const char *set(const char *arguments, bool *is_error) {
    return stfx_call("set_position", arguments, is_error);
}

static void t_positions_are_listed_by_id(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, stfx_call("list_positions", NULL, &is_error),
                 "5 positions.\n"
                 "  1 | barman | EUR 70.00\n"
                 "  2 | host | EUR 65.00\n"
                 "  3 | security | no pay\n"
                 "  4 | door | EUR 60.00\n"
                 "  5 | dj | EUR 90.00\n");
    CHECK(t, !is_error);
    CHECK(t, stfx_open(stfx_local("2026-12-01", 12, 0)));
    CHECK_EQ_STR(t, stfx_call("list_positions", "{}", &is_error), "0 positions.\n");
}

static void t_a_new_name_adds_a_position(ctest_t *t) {
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t, set("{\"name\":\"wardrobe\",\"pay_cents\":5000}", &is_error),
                 "Added position wardrobe (id 6).\n  6 | wardrobe | EUR 50.00\n");
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark + 1u);
    CHECK_EQ_U64(t, stfx_log_type(mark), SHIFTS_POSITION_SET);
    CHECK_EQ_STR(t, set("{\"name\":\"cloak\"}", &is_error), "Added position cloak (id 7).\n  7 | cloak | no pay\n");
}

static void t_a_known_name_changes_its_pay_or_stays(ctest_t *t) {
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, set("{\"name\":\"BARMAN\",\"pay_cents\":7500}", &is_error),
                 "Changed position barman (id 1).\n  1 | barman | EUR 75.00\n");
    mark = stfx_log_len();
    CHECK_EQ_STR(t, set("{\"name\":\"barman\"}", &is_error), "Unchanged: position barman (id 1).\n  1 | barman | EUR 75.00\n");
    CHECK_EQ_STR(t, set("{\"name\":\"barman\",\"pay_cents\":7500}", &is_error),
                 "Unchanged: position barman (id 1).\n  1 | barman | EUR 75.00\n");
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark);
}

static void t_an_id_renames_or_changes_pay(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, set("{\"id\":4,\"name\":\"doorman\"}", &is_error),
                 "Changed position doorman (id 4).\n  4 | doorman | EUR 60.00\n");
    CHECK_EQ_STR(t, set("{\"id\":2,\"pay_cents\":null}", &is_error), "Changed position host (id 2).\n  2 | host | no pay\n");
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, set("{\"id\":2,\"name\":\"Barman\"}", &is_error),
                 "Refused: a position with that name exists already.\n");
    CHECK(t, is_error);
}

static void t_the_thirty_third_position_is_refused(ctest_t *t) {
    bool is_error = true;
    char arguments[64];
    int n;
    CHECK(t, stfx_scene());
    for (n = 6; n <= 32; n++) {
        snprintf(arguments, sizeof arguments, "{\"name\":\"helper %d\"}", n);
        set(arguments, &is_error);
        CHECK(t, !is_error);
    }
    CHECK_EQ_STR(t, set("{\"name\":\"one more\"}", &is_error),
                 "Refused: there are 32 positions already; change one with set_position and its id.\n");
    CHECK(t, is_error);
    CHECK(t, !strncmp(stfx_call("list_positions", NULL, &is_error), "32 positions.\n", 14));
}

CTEST_SUITE("shifttool_position", {"positions_are_listed_by_id", t_positions_are_listed_by_id},
            {"a_new_name_adds_a_position", t_a_new_name_adds_a_position},
            {"a_known_name_changes_its_pay_or_stays", t_a_known_name_changes_its_pay_or_stays},
            {"an_id_renames_or_changes_pay", t_an_id_renames_or_changes_pay},
            {"the_thirty_third_position_is_refused", t_the_thirty_third_position_is_refused})
