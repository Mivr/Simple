#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "lib/rt/evtest/evtest.h"

enum { AREA_BYTES = 4096, SCOPE_BASE = 4096, FOREIGN_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS };

typedef struct ring_note {
    uint64_t serial;
} ring_note;

static const ev_field ring_note_fields[] = {
    {.name = "serial", .scalar = EV_U64, .offset = offsetof(ring_note, serial), .count = 1},
};

static const ev_entry ring_note_entry = {
    .name = "ring.note", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(ring_note),
    .fields = ring_note_fields, .field_count = 1};

static const ev_entry *const first_entries[] = {&roll_present_entry};
static const ev_entry *const second_entries[] = {&ring_note_entry, &roll_present_entry};
static const ev_entry *const third_entries[] = {&ring_note_entry};
static const ev_entry *const foreign_entries[] = {&roll_present_entry};
static const ev_catalog *const libraries[] = {&roll_library};

static const ev_catalog first_catalog = {.name = "alpha.ring", .scope = 1, .entries = first_entries, .entry_count = 1,
                                         .libraries = libraries, .library_count = 1};
static const ev_catalog second_catalog = {.name = "beta.ring", .scope = 1, .entries = second_entries, .entry_count = 2,
                                          .libraries = libraries, .library_count = 1};
static const ev_catalog third_catalog = {.name = "gamma.ring", .scope = 1, .entries = third_entries, .entry_count = 1,
                                         .libraries = libraries, .library_count = 1};
static const ev_catalog third_foreign = {.name = "gamma.foreign", .scope = EV_SCOPE_FOREIGN,
                                         .entries = foreign_entries, .entry_count = 1};

static roll_state first_state;
static roll_state second_state;
static roll_state third_state;
static const roll_state initial_label = {.label = {.len = 4, .text = "tide"}};

static const ev_instance first_instances[] = {
    {.module = &roll_module, .state = &first_state, .initial = &initial_label, .state_bytes = sizeof first_state}};
static const ev_instance second_instances[] = {
    {.module = &roll_module, .state = &second_state, .initial = &initial_label, .state_bytes = sizeof second_state}};
static const ev_instance third_instances[] = {
    {.module = &roll_module, .state = &third_state, .initial = &initial_label, .state_bytes = sizeof third_state}};

static const ev_subsystem first_subsystem = {
    .name = "ring", .catalog = &first_catalog, .instances = first_instances, .instance_count = 1};
static const ev_subsystem second_subsystem = {
    .name = "ring", .catalog = &second_catalog, .instances = second_instances, .instance_count = 1};
static const ev_subsystem third_subsystem = {
    .name = "ring", .catalog = &third_catalog, .instances = third_instances, .instance_count = 1};

static _Alignas(8) unsigned char first_area[AREA_BYTES];
static _Alignas(8) unsigned char second_area[AREA_BYTES];
static evtest_kit first_bench;
static evtest_kit second_bench;

static bool open_bench(evtest_kit *bench, const ev_subsystem *subsystem, const char *system_name, unsigned char *area) {
    evtest_config config = {.system_name = system_name, .subsystem = subsystem, .module = "roll.call",
                            .area = area, .area_bytes = AREA_BYTES};
    evtest_kit_config extra = {.journal = NULL, .journal_bytes = 0};
    return evtest_kit_open(bench, &config, &extra, NULL) == EVTEST_OK;
}

static bool start_bench(evtest_kit *bench, ev_head *head, const unsigned char **payload) {
    ev_started started = {.starts = 1};
    evtest_event event = {.kind = EV_KIND_STARTED, .len = sizeof started, .payload = &started, .time_us = 1};
    if (evtest_kit_deliver(bench, &event) != EVTEST_OK) return false;
    return evtest_output_count(&bench->bench) == 1 && evtest_output(&bench->bench, 0, head, payload);
}

static void t_present_kind_is_the_index_the_catalog_lists_it_at(ctest_t *test) {
    ev_head first = {0};
    ev_head second = {0};
    const unsigned char *payload = NULL;
    CHECK(test, open_bench(&first_bench, &first_subsystem, "alpha", first_area));
    CHECK(test, open_bench(&second_bench, &second_subsystem, "beta", second_area));
    CHECK(test, start_bench(&first_bench, &first, &payload));
    CHECK(test, start_bench(&second_bench, &second, &payload));
    CHECK_EQ_U64(test, first.kind, SCOPE_BASE + 0);
    CHECK_EQ_U64(test, second.kind, SCOPE_BASE + 1);
    CHECK_EQ_U64(test, first.len, second.len);
}

static void t_two_benches_run_the_same_module_object(ctest_t *test) {
    CHECK(test, first_instances[0].module == second_instances[0].module);
    CHECK(test, second_instances[0].module == &roll_module);
    CHECK_EQ_STR(test, roll_module.name, "roll.call");
}

static void t_payloads_of_two_subsystems_are_equal_though_the_kinds_differ(ctest_t *test) {
    ev_head first = {0};
    ev_head second = {0};
    const unsigned char *first_payload = NULL;
    const unsigned char *second_payload = NULL;
    CHECK(test, open_bench(&first_bench, &first_subsystem, "alpha", first_area));
    CHECK(test, open_bench(&second_bench, &second_subsystem, "beta", second_area));
    CHECK(test, start_bench(&first_bench, &first, &first_payload));
    CHECK(test, start_bench(&second_bench, &second, &second_payload));
    if (first_payload == NULL || second_payload == NULL) return;
    CHECK(test, first.kind != second.kind);
    CHECK_EQ_MEM(test, first_payload, first.len, second_payload, second.len);
}

static void t_present_without_a_subsystem_entry_lands_in_the_foreign_catalog(ctest_t *test) {
    static _Alignas(8) unsigned char area[AREA_BYTES];
    static evtest_kit bench;
    ev_head head = {0};
    const unsigned char *payload = NULL;
    evtest_config config = {.system_name = "gamma", .subsystem = &third_subsystem, .foreign = &third_foreign,
                            .module = "roll.call", .area = area, .area_bytes = AREA_BYTES};
    evtest_kit_config extra = {.journal = NULL, .journal_bytes = 0};
    evwire_report report;
    evtest_rc opened = evtest_kit_open(&bench, &config, &extra, &report);
    CHECK_EQ_I64(test, report.finding, 0);
    CHECK_EQ_I64(test, opened, EVTEST_OK);
    CHECK(test, start_bench(&bench, &head, &payload));
    CHECK_EQ_U64(test, head.kind, FOREIGN_KIND);
}

static void t_both_benches_hold_the_same_label_in_their_own_state(ctest_t *test) {
    const roll_label *first;
    const roll_label *second;
    CHECK(test, open_bench(&first_bench, &first_subsystem, "alpha", first_area));
    CHECK(test, open_bench(&second_bench, &second_subsystem, "beta", second_area));
    first = evtest_state(&first_bench.bench, "roll.label", NULL);
    second = evtest_state(&second_bench.bench, "roll.label", NULL);
    CHECK(test, first == &first_state.label && second == &second_state.label);
    CHECK(test, first != second);
}

CTEST_SUITE("roll_relocation",
            {"present_kind_is_the_index_the_catalog_lists_it_at", t_present_kind_is_the_index_the_catalog_lists_it_at},
            {"two_benches_run_the_same_module_object", t_two_benches_run_the_same_module_object},
            {"payloads_of_two_subsystems_are_equal_though_the_kinds_differ",
             t_payloads_of_two_subsystems_are_equal_though_the_kinds_differ},
            {"present_without_a_subsystem_entry_lands_in_the_foreign_catalog",
             t_present_without_a_subsystem_entry_lands_in_the_foreign_catalog},
            {"both_benches_hold_the_same_label_in_their_own_state", t_both_benches_hold_the_same_label_in_their_own_state})
