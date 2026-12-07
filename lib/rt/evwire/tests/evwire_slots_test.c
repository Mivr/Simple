#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/expect.h"
#include "lib/rt/evwire/tests/fixtures/fixtures.h"
#include "lib/rt/evwire/tests/kit.h"

enum { NONE = EVWIRE_NONE, WATCH_BYTES = 8 };

static const evwire_place DESK = {.system = DEMO_KIOSK, .subsystem = 0, .instance = 0};
static const evwire_place COUNTER = {.system = DEMO_TALLY, .subsystem = 0, .instance = 0};
static const evwire_place BANK_SECOND = {.system = 0, .subsystem = 1, .instance = 1};
static _Alignas(8) unsigned char watch_state[WATCH_BYTES];

static const ev_entry *const roll_slot[] = {&evwire_roll_present_entry};
static const ev_entry *const open_slot[] = {NULL};

static const ev_handler watch_handlers[] = {
    {.kind = SLOT_FIRST, .least = sizeof(roll_present), .entry = &evwire_roll_present_entry, .handle = fix_handle},
};

static const ev_fold watch_folds[] = {
    {.kind = SLOT_FIRST, .least = sizeof(roll_present), .entry = &evwire_roll_present_entry, .fold = fix_fold},
};

static const ev_selector watch_selectors[] = {
    {.name = "roll.seen", .offset = 0, .bytes = WATCH_BYTES, .folds = watch_folds, .fold_count = 1},
};

static const ev_module watch_handled = {.name = "roll.watch", .handlers = watch_handlers, .handler_count = 1,
                                        .slots = roll_slot, .slot_count = 1};

static const ev_module watch_folded = {.name = "roll.watch", .selectors = watch_selectors, .selector_count = 1,
                                       .slots = roll_slot, .slot_count = 1, .state_bytes = WATCH_BYTES};

static const ev_emit relay_emits[] = {{.kind = SLOT_FIRST, .most = 1, .entry = NULL}};

static const ev_handler relay_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = fix_handle,
     .emits = relay_emits, .emit_count = 1},
};

static const ev_module relay_module = {.name = "roll.relay", .handlers = relay_handlers, .handler_count = 1,
                                       .slots = open_slot, .slot_count = 1};

static const ev_module open_handled = {.name = "roll.watch", .handlers = watch_handlers, .handler_count = 1,
                                       .slots = open_slot, .slot_count = 1};

static void found(ctest_t *test, kit_app *kit, expect_report expect) {
    expect_found(test, &kit->application, &expect);
}

static void sized(ctest_t *test, kit_app *kit, uint64_t bytes, uint64_t limit) {
    evwire_args args = {.application = &kit->application, .mode = EVWIRE_STRICT};
    evwire_report report;
    CHECK_EQ_I64(test, evwire_check(&args, &report), EVWIRE_INSTANCE);
    CHECK_EQ_U64(test, report.bytes, bytes);
    CHECK_EQ_U64(test, report.limit, limit);
}

static ev_instance *bank_second(kit_app *kit, const ev_module *module, uint16_t binds) {
    ev_instance *added = kit_instance(kit, &BANK_SECOND);
    *added = (ev_instance){.module = module, .state = watch_state, .state_bytes = module->state_bytes,
                           .binds = kit_binds(kit, &BANK_SECOND), .bind_count = binds};
    kit_subsystem(kit, 0, 1)->instance_count = 2;
    return added;
}

static void t_instance_state_bytes_differ_from_module(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_instance(kit, &COUNTER)->state_bytes = COUNTER_STATE_BYTES - 8;
    found(test, kit, (expect_report){EVWIRE_INSTANCE, DEMO_TALLY, 0, 0, NONE, NONE});
    sized(test, kit, COUNTER_STATE_BYTES - 8, COUNTER_STATE_BYTES);
    kit_instance(kit, &COUNTER)->state_bytes = COUNTER_STATE_BYTES;
    expect_passes(test, &kit->application);
}

static void t_shared_instance_with_handlers_or_slots(ctest_t *test) {
    kit_app *kit = kit_money();
    kit_module *book = kit_module_named(kit, "money.sales_book");
    book->handlers[0] = watch_handlers[0];
    book->module.handler_count = 1;
    found(test, kit, (expect_report){EVWIRE_INSTANCE, 0, NONE, 0, NONE, NONE});
    book->module.handler_count = 0;
    book->slots[0] = &evwire_roll_present_entry;
    book->module.slot_count = 1;
    found(test, kit, (expect_report){EVWIRE_INSTANCE, 0, NONE, 0, NONE, NONE});
    book->module.slot_count = 0;
    expect_passes(test, &kit->application);
}

static void t_selector_part_outside_state_or_empty(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *counter = kit_module_named(kit, "counts.counter");
    counter->selectors[0].bytes = COUNTER_STATE_BYTES + 8;
    found(test, kit, (expect_report){EVWIRE_INSTANCE, DEMO_TALLY, 0, 0, NONE, 0});
    sized(test, kit, COUNTER_STATE_BYTES + 8, COUNTER_STATE_BYTES);
    counter->selectors[0].bytes = 0;
    found(test, kit, (expect_report){EVWIRE_INSTANCE, DEMO_TALLY, 0, 0, NONE, 0});
    counter->selectors[0].bytes = COUNTER_STATE_BYTES;
    counter->selectors[0].offset = UINT32_MAX;
    found(test, kit, (expect_report){EVWIRE_INSTANCE, DEMO_TALLY, 0, 0, NONE, 0});
    counter->selectors[0].offset = 0;
    expect_passes(test, &kit->application);
}

static void t_selector_parts_overlap(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->selectors[1].offset = DESK_BOOK_BYTES - 8;
    desk->selectors[1].bytes = DESK_ROSTER_BYTES;
    found(test, kit, (expect_report){EVWIRE_INSTANCE, DEMO_KIOSK, 0, 0, NONE, 1});
    desk->selectors[1].offset = DESK_BOOK_BYTES;
    expect_passes(test, &kit->application);
}

static void t_slot_kind_past_the_slots(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->handlers[1].kind = SLOT_THIRD + 1;
    found(test, kit, (expect_report){EVWIRE_SLOT, DEMO_KIOSK, 0, 0, SLOT_THIRD + 1, 1});
    desk->handlers[1].kind = SLOT_SECOND;
    expect_passes(test, &kit->application);
}

static void t_slot_row_entry_differs_from_the_slot(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->handlers[1].entry = &evwire_counts_refused_entry;
    found(test, kit, (expect_report){EVWIRE_SLOT, DEMO_KIOSK, 0, 0, SLOT_SECOND, 1});
    desk->handlers[1].entry = &evwire_counts_added_entry;
    desk->emits[0][2].entry = NULL;
    found(test, kit, (expect_report){EVWIRE_SLOT, DEMO_KIOSK, 0, 0, SLOT_FIRST, 0});
    desk->emits[0][2].entry = &evwire_counts_add_entry;
    expect_passes(test, &kit->application);
}

static void t_named_slot_that_does_not_resolve(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_system(kit, DEMO_KIOSK)->foreign = NULL;
    found(test, kit, (expect_report){EVWIRE_SLOT, DEMO_KIOSK, 0, 0, SLOT_FIRST, NONE});
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &DESK, 0), EV_NO_KIND);
    kit_system(kit, DEMO_KIOSK)->foreign = &kiosk_foreign_catalog;
    expect_passes(test, &kit->application);
}

static void t_bind_past_slots_without_entry_or_with_another_entry(ctest_t *test) {
    static const ev_bind bad[] = {{3, FOREIGN_COUNTS_ADD}, {0, FOREIGN_COUNTS_REFUSED + 1}, {0, FOREIGN_COUNTS_ADDED},
                                  {0, SLOT_FIRST}};
    kit_app *kit = kit_demo();
    ev_instance *desk = kit_instance(kit, &DESK);
    ev_bind *binds = kit_binds(kit, &DESK);
    desk->bind_count = 1;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        binds[0] = bad[index];
        found(test, kit, (expect_report){EVWIRE_SLOT, DEMO_KIOSK, 0, 0, bad[index].kind, 0});
    }
    binds[0] = (ev_bind){0, FOREIGN_COUNTS_ADD};
    expect_passes(test, &kit->application);
    binds[1] = binds[0];
    desk->bind_count = 2;
    found(test, kit, (expect_report){EVWIRE_SLOT, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADD, 1});
}

static void t_handled_slot_bound_to_another_subsystem_kind(ctest_t *test) {
    kit_app *kit = kit_money();
    ev_instance *watch = bank_second(kit, &watch_handled, 1);
    kit_binds(kit, &BANK_SECOND)[0] = (ev_bind){0, MONEY_ROLL_PRESENT};
    found(test, kit, (expect_report){EVWIRE_SLOT, 0, 1, 1, MONEY_ROLL_PRESENT, 0});
    watch->module = &watch_folded;
    watch->state_bytes = WATCH_BYTES;
    expect_passes(test, &kit->application);
}

static void t_emitted_slot_bound_to_another_subsystem_kind(ctest_t *test) {
    kit_app *kit = kit_money();
    const evwire_place bank_roll = {.system = 0, .subsystem = 1, .instance = 0};
    kit_binds(kit, &bank_roll)[0] = (ev_bind){0, MONEY_ROLL_PRESENT};
    kit_instance(kit, &bank_roll)->bind_count = 1;
    found(test, kit, (expect_report){EVWIRE_SLOT, 0, 1, 0, MONEY_ROLL_PRESENT, 0});
    kit_binds(kit, &bank_roll)[0] = (ev_bind){0, BANK_ROLL_PRESENT};
    expect_passes(test, &kit->application);
}

static void t_fan_in_binds_fold_two_kinds(ctest_t *test) {
    kit_app *kit = kit_money();
    ev_bind *binds = kit_binds(kit, &BANK_SECOND);
    bank_second(kit, &watch_folded, 2);
    binds[0] = (ev_bind){0, BANK_ROLL_PRESENT};
    binds[1] = (ev_bind){0, MONEY_ROLL_PRESENT};
    expect_passes(test, &kit->application);
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &BANK_SECOND, 0), BANK_ROLL_PRESENT);
    binds[1] = (ev_bind){0, BANK_ROLL_PRESENT};
    found(test, kit, (expect_report){EVWIRE_SLOT, 0, 1, 1, BANK_ROLL_PRESENT, 1});
}

static void t_open_slot_emits_its_bound_kind_or_stays_inert(ctest_t *test) {
    kit_app *kit = kit_money();
    ev_bind *binds = kit_binds(kit, &BANK_SECOND);
    bank_second(kit, &relay_module, 0);
    expect_passes(test, &kit->application);
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &BANK_SECOND, 0), EV_NO_KIND);
    binds[0] = (ev_bind){0, BANK_PAID};
    kit_instance(kit, &BANK_SECOND)->bind_count = 1;
    expect_passes(test, &kit->application);
    CHECK_EQ_U64(test, evwire_slot_kind(&kit->application, &BANK_SECOND, 0), BANK_PAID);
    binds[0] = (ev_bind){0, MONEY_SALE};
    found(test, kit, (expect_report){EVWIRE_SLOT, 0, 1, 1, MONEY_SALE, 0});
}

static void t_open_slot_outside_an_emit_row(ctest_t *test) {
    kit_app *kit = kit_money();
    ev_instance *watch = bank_second(kit, &open_handled, 0);
    found(test, kit, (expect_report){EVWIRE_SLOT, 0, 1, 1, SLOT_FIRST, 0});
    watch->module = &watch_handled;
    expect_passes(test, &kit->application);
}

CTEST_SUITE("evwire_slots",
            {"instance_state_bytes_differ_from_module", t_instance_state_bytes_differ_from_module},
            {"shared_instance_with_handlers_or_slots", t_shared_instance_with_handlers_or_slots},
            {"selector_part_outside_state_or_empty", t_selector_part_outside_state_or_empty},
            {"selector_parts_overlap", t_selector_parts_overlap},
            {"slot_kind_past_the_slots", t_slot_kind_past_the_slots},
            {"slot_row_entry_differs_from_the_slot", t_slot_row_entry_differs_from_the_slot},
            {"named_slot_that_does_not_resolve", t_named_slot_that_does_not_resolve},
            {"bind_past_slots_without_entry_or_with_another_entry", t_bind_past_slots_without_entry_or_with_another_entry},
            {"handled_slot_bound_to_another_subsystem_kind", t_handled_slot_bound_to_another_subsystem_kind},
            {"emitted_slot_bound_to_another_subsystem_kind", t_emitted_slot_bound_to_another_subsystem_kind},
            {"fan_in_binds_fold_two_kinds", t_fan_in_binds_fold_two_kinds},
            {"open_slot_emits_its_bound_kind_or_stays_inert", t_open_slot_emits_its_bound_kind_or_stays_inert},
            {"open_slot_outside_an_emit_row", t_open_slot_outside_an_emit_row})
