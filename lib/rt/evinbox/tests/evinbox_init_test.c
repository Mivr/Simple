#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

static const kit_shape SMALL = {.inbox_bytes = 256, .inbox_inputs = 8, .text_max = 64};

static void t_init_makes_an_empty_inbox_over_the_storage(ctest_t *test) {
    kit_storage *storage = kit_storage_open(256);
    evinbox inbox;
    CHECK(test, evinbox_kit_open(&inbox, storage, &SMALL));
    CHECK_EQ_U64(test, inbox.cap, 256);
    CHECK_EQ_U64(test, inbox.max_entries, 8);
    CHECK_EQ_U64(test, inbox.first, 0);
    CHECK_EQ_U64(test, inbox.end, 0);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK(test, inbox.inbox_next);
    CHECK_EQ_U64(test, inbox.system, 0);
    CHECK(test, inbox.bytes == storage->bytes);
    CHECK(test, evinbox_kit_guards_hold(storage, 256));
}

static void t_init_rounds_the_declared_bytes_up_to_eight(ctest_t *test) {
    kit_shape shape = {.inbox_bytes = 101, .inbox_inputs = 3, .text_max = 64};
    kit_storage *storage = kit_storage_open(104);
    evinbox inbox;
    CHECK(test, evinbox_kit_open(&inbox, storage, &shape));
    CHECK_EQ_U64(test, inbox.cap, 104);
    CHECK_EQ_U64(test, inbox.max_entries, 3);
    CHECK(test, evinbox_kit_guards_hold(storage, 104));
}

static void t_init_zeroes_a_dirty_storage(ctest_t *test) {
    kit_storage *storage = kit_storage_open(256);
    evinbox inbox;
    memset(storage->bytes, 0x77, 256);
    CHECK(test, evinbox_kit_open(&inbox, storage, &SMALL));
    CHECK(test, evinbox_kit_all_zero(storage->bytes, 256));
    CHECK(test, evinbox_kit_guards_hold(storage, 256));
}

static void t_init_refuses_null_pointers_and_changes_nothing(ctest_t *test) {
    kit_storage *storage = kit_storage_open(256);
    evinbox inbox;
    const evplan *plan;
    CHECK(test, evinbox_kit_open(&inbox, storage, &SMALL));
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 5), EVINBOX_OK);
    plan = inbox.plan;
    kit_snapshot(&inbox);
    CHECK(test, !evinbox_init(NULL, plan, 0, storage->bytes));
    CHECK(test, !evinbox_init(&inbox, NULL, 0, storage->bytes));
    CHECK(test, !evinbox_init(&inbox, plan, 0, NULL));
    CHECK(test, kit_unchanged(&inbox));
}

static void t_init_refuses_unaligned_bytes(ctest_t *test) {
    kit_storage *storage = kit_storage_open(256);
    const evplan *plan = evinbox_kit_plan(&SMALL);
    evinbox inbox;
    for (uint32_t shift = 1; shift < 8; shift++) CHECK(test, !evinbox_init(&inbox, plan, 0, storage->bytes + shift));
    CHECK(test, evinbox_init(&inbox, plan, 0, storage->bytes + 8));
}

static void t_init_refuses_an_unbuilt_plan(ctest_t *test) {
    kit_storage *storage = kit_storage_open(256);
    static evplan unbuilt;
    evinbox inbox;
    memset(&unbuilt, 0, sizeof unbuilt);
    CHECK(test, !evinbox_init(&inbox, &unbuilt, 0, storage->bytes));
    CHECK(test, evinbox_kit_guards_hold(storage, 256));
}

static void t_init_refuses_an_unknown_system(ctest_t *test) {
    kit_storage *storage = kit_storage_open(256);
    const evplan *plan = evinbox_kit_plan(&SMALL);
    evinbox inbox;
    CHECK(test, !evinbox_init(&inbox, plan, 1, storage->bytes));
    CHECK(test, !evinbox_init(&inbox, plan, 0xFFFF, storage->bytes));
    CHECK(test, evinbox_init(&inbox, plan, 0, storage->bytes));
}

static void t_init_again_empties_a_used_inbox(ctest_t *test) {
    kit_storage *storage = kit_storage_open(256);
    evinbox inbox;
    CHECK(test, evinbox_kit_open(&inbox, storage, &SMALL));
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 5), EVINBOX_OK);
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 6), EVINBOX_OK);
    CHECK(test, evinbox_init(&inbox, inbox.plan, 0, storage->bytes));
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK(test, inbox.inbox_next);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, 256));
}

CTEST_SUITE("evinbox_init",
            {"init_makes_an_empty_inbox_over_the_storage", t_init_makes_an_empty_inbox_over_the_storage},
            {"init_rounds_the_declared_bytes_up_to_eight", t_init_rounds_the_declared_bytes_up_to_eight},
            {"init_zeroes_a_dirty_storage", t_init_zeroes_a_dirty_storage},
            {"init_refuses_null_pointers_and_changes_nothing", t_init_refuses_null_pointers_and_changes_nothing},
            {"init_refuses_unaligned_bytes", t_init_refuses_unaligned_bytes},
            {"init_refuses_an_unbuilt_plan", t_init_refuses_an_unbuilt_plan},
            {"init_refuses_an_unknown_system", t_init_refuses_an_unknown_system},
            {"init_again_empties_a_used_inbox", t_init_again_empties_a_used_inbox})
