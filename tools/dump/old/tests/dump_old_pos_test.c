#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { IMAGE = 1 << 17 };

static unsigned char g_before[IMAGE];
static unsigned char g_after[IMAGE];

static void pos_seed(void) {
    fx_pos_group(3, "Drinks");
    fx_pos_category(3, 10, "Main bar");
    fx_pos_item(1, 501, 450, "Lemonade");
    fx_pos_change(1, 1, 500, "Lemonade big");
    fx_pos_rejected(7);
}

static void t_an_empty_log_dumps_the_pos_counts_at_zero(ctest_t *test) {
    dump_old_fx_start();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("pos."), 1);
    CHECK(test, fx_has("pos.counts items=0 groups=0 changes=0 rejected=0 unapplied=0 next_key=0 next_change=0 "
                       "category_next_key=0 category_next_change=0 category_changes=0"));
}

static void t_the_pos_family_is_left_out_unless_asked_for(ctest_t *test) {
    dump_old_fx_start();
    pos_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_PHASE3), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("pos."), 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_VENUE | DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("pos."), 0);
}

static void t_an_item_prints_its_stored_fields_name_and_groups(ctest_t *test) {
    dump_old_fx_start();
    pos_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("pos.item key=1 pos_id=501 price=450 tax_group=2 unit=1 group_1=3 group_2=0 group_3=0 group_4=0 "
                       "n_groups=1 status=0 forbid=0 flags=16 last=0 inv=\"ITEM-0001\" name=\"Lemonade\""));
    CHECK_EQ_U64(test, fx_report()->events, fx_facts());
}

static void t_a_group_prints_with_the_category_that_follows_it(ctest_t *test) {
    dump_old_fx_start();
    pos_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("pos.group group=3 flags=0 name=\"Drinks\""));
    CHECK(test, fx_has("pos.category group=3 key=0 order=10 stand=2 change=0 rev=0 want_order=0 flags=1 kind=0 state=0 "
                       "mask=0 stand_name=\"Main bar\" want_name=\"\" reason=\"\""));
    CHECK(test, fx_ordered("pos.group group=3", "pos.category group=3"));
}

static void t_a_waiting_change_prints_its_request_and_name(ctest_t *test) {
    dump_old_fx_start();
    pos_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("pos.change change=1 rev=1 key=1 price=500 group=0 tax_group=0 unit=0 kind=2 state=1 mask=3 forbid=0 "
                       "name=\"Lemonade big\" reason=\"\""));
}

static void t_the_pos_counts_hold_the_next_numbers_and_rejections(ctest_t *test) {
    dump_old_fx_start();
    pos_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("pos.counts items=1 groups=1 changes=1 rejected=1 unapplied=0 next_key=2 next_change=2 "
                       "category_next_key=0 category_next_change=0 category_changes=0"));
}

static void t_the_old_log_is_unchanged_after_a_pos_dump(ctest_t *test) {
    size_t size;
    dump_old_fx_start();
    pos_seed();
    CHECK(test, fx_seal());
    size = fx_log_image(g_before, IMAGE);
    CHECK(test, size > 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_report()->torn_bytes, 0);
    CHECK_EQ_U64(test, fx_log_image(g_after, IMAGE), size);
    CHECK(test, memcmp(g_before, g_after, size) == 0);
}

CTEST_SUITE("dump_old_pos",
            {"an_empty_log_dumps_the_pos_counts_at_zero", t_an_empty_log_dumps_the_pos_counts_at_zero},
            {"the_pos_family_is_left_out_unless_asked_for", t_the_pos_family_is_left_out_unless_asked_for},
            {"an_item_prints_its_stored_fields_name_and_groups", t_an_item_prints_its_stored_fields_name_and_groups},
            {"a_group_prints_with_the_category_that_follows_it", t_a_group_prints_with_the_category_that_follows_it},
            {"a_waiting_change_prints_its_request_and_name", t_a_waiting_change_prints_its_request_and_name},
            {"the_pos_counts_hold_the_next_numbers_and_rejections", t_the_pos_counts_hold_the_next_numbers_and_rejections},
            {"the_old_log_is_unchanged_after_a_pos_dump", t_the_old_log_is_unchanged_after_a_pos_dump})
