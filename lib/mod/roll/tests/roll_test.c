#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "lib/rt/evtest/evtest.h"

enum { AREA_BYTES = 4096, RING_SCOPE_BASE = 4096, PRESENT_KIND = 4096 };

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static roll_state bench_state;
static roll_state bench_initial;
static evtest bench;

static const ev_instance bench_instances[] = {
    {.module = &roll_module, .state = &bench_state, .initial = &bench_initial, .state_bytes = sizeof bench_state},
};

static const ev_entry *const ring_entries[] = {&roll_present_entry};
static const ev_catalog *const ring_libraries[] = {&roll_library};

static const ev_catalog ring_catalog = {.name = "demo.ring", .scope = 1, .entries = ring_entries, .entry_count = 1,
                                        .libraries = ring_libraries, .library_count = 1};

static const ev_subsystem bench_subsystem = {
    .name = "ring", .catalog = &ring_catalog, .instances = bench_instances, .instance_count = 1};

static bool open_with_label(const char *text, uint16_t length) {
    evtest_config config = {.system_name = "demo", .subsystem = &bench_subsystem, .module = "roll.call",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evwire_report report;
    memset(&bench_initial, 0, sizeof bench_initial);
    memcpy(bench_initial.label.text, text, strlen(text) < sizeof bench_initial.label.text ? strlen(text) : sizeof bench_initial.label.text);
    bench_initial.label.len = length;
    return evtest_open(&bench, &config, &report) == EVTEST_OK;
}

static bool open_with_text(const char *text) {
    return open_with_label(text, (uint16_t)strlen(text));
}

static evtest_rc start_as(uint64_t starts, int64_t time_us, bool stored) {
    ev_started started = {.starts = starts};
    evtest_event event = {.kind = EV_KIND_STARTED, .len = sizeof started, .payload = &started, .time_us = time_us,
                          .stored = stored};
    return evtest_deliver(&bench, &event);
}

static evtest_rc start(uint64_t starts) {
    return start_as(starts, 1000, false);
}

static bool only_output(ev_head *head, const unsigned char **payload) {
    return evtest_output_count(&bench) == 1 && evtest_output(&bench, 0, head, payload);
}

static void check_present(ctest_t *test, const char *label, uint16_t length) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    roll_present present;
    CHECK(test, only_output(&head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.kind, PRESENT_KIND);
    CHECK_EQ_U64(test, head.len, ROLL_PRESENT_BYTES + length);
    memcpy(&present, payload, sizeof present);
    CHECK_EQ_U64(test, present.system, 1);
    CHECK_EQ_U64(test, present.base, RING_SCOPE_BASE);
    CHECK_EQ_U64(test, present.label_bytes, length);
    CHECK_EQ_MEM(test, payload + sizeof present, length, label, length);
}

static void t_started_emits_one_present_with_starts_system_base_and_label(ctest_t *test) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    roll_present present;
    CHECK(test, open_with_text("lantern"));
    CHECK_EQ_I64(test, start(3), EVTEST_OK);
    check_present(test, "lantern", 7);
    CHECK(test, only_output(&head, &payload));
    if (payload == NULL) return;
    memcpy(&present, payload, sizeof present);
    CHECK_EQ_U64(test, present.starts, 3);
}

static void t_present_carries_the_cause_and_the_time_of_the_started_input(ctest_t *test) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, open_with_text("lantern"));
    CHECK_EQ_I64(test, start_as(1, 123456, false), EVTEST_OK);
    CHECK(test, only_output(&head, &payload));
    CHECK_EQ_U64(test, head.cause, 1);
    CHECK_EQ_U64(test, head.seq, 2);
    CHECK_EQ_I64(test, head.time_us, 123456);
}

static void t_present_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x10,
                                             0x05, 0x00, 0x00, 0x00, 'a',  'l',  'p',  'h',  'a'};
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, open_with_text("alpha"));
    CHECK_EQ_I64(test, start(7), EVTEST_OK);
    CHECK(test, only_output(&head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.len, sizeof expected);
    CHECK_EQ_MEM(test, payload, head.len, expected, sizeof expected);
}

static void t_empty_label_emits_a_present_without_tail(ctest_t *test) {
    CHECK(test, open_with_text(""));
    CHECK_EQ_I64(test, start(1), EVTEST_OK);
    check_present(test, "", 0);
}

static void t_label_of_exactly_thirty_two_is_emitted_whole(ctest_t *test) {
    const char *label = "abcdefghijklmnopqrstuvwxyz012345";
    CHECK(test, open_with_text(label));
    CHECK_EQ_I64(test, start(1), EVTEST_OK);
    check_present(test, label, 32);
}

static void t_label_of_thirty_three_emits_nothing(ctest_t *test) {
    CHECK(test, open_with_label("abcdefghijklmnopqrstuvwxyz012345", 33));
    CHECK_EQ_I64(test, start(1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
}

static void t_label_of_the_largest_length_emits_nothing(ctest_t *test) {
    CHECK(test, open_with_label("abcdefghijklmnopqrstuvwxyz012345", UINT16_MAX));
    CHECK_EQ_I64(test, start(1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
}

static void t_stored_started_is_handled_like_a_fresh_one(ctest_t *test) {
    CHECK(test, open_with_text("lantern"));
    CHECK_EQ_I64(test, start_as(2, 500, true), EVTEST_OK);
    check_present(test, "lantern", 7);
}

static void t_started_with_unknown_time_is_handled(ctest_t *test) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, open_with_text("lantern"));
    CHECK_EQ_I64(test, start_as(1, INT64_MIN, false), EVTEST_OK);
    CHECK(test, only_output(&head, &payload));
    CHECK(test, !ev_time_known(&head));
}

static void t_largest_start_count_is_copied(ctest_t *test) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    roll_present present;
    CHECK(test, open_with_text("x"));
    CHECK_EQ_I64(test, start(UINT64_MAX), EVTEST_OK);
    CHECK(test, only_output(&head, &payload));
    if (payload == NULL) return;
    memcpy(&present, payload, sizeof present);
    CHECK_EQ_U64(test, present.starts, UINT64_MAX);
}

static void t_second_start_replaces_the_outputs_of_the_first(ctest_t *test) {
    CHECK(test, open_with_text("lantern"));
    CHECK_EQ_I64(test, start(1), EVTEST_OK);
    CHECK_EQ_I64(test, start(2), EVTEST_OK);
    check_present(test, "lantern", 7);
}

static void t_label_selector_holds_the_initial_label(ctest_t *test) {
    uint32_t bytes = 0;
    const roll_label *label;
    CHECK(test, open_with_text("lantern"));
    label = evtest_state(&bench, "roll.label", &bytes);
    CHECK(test, label != NULL && bytes == sizeof(roll_label));
    if (label == NULL) return;
    CHECK_EQ_U64(test, label->len, 7);
    CHECK_EQ_MEM(test, label->text, 7, "lantern", 7);
}

static void t_label_selector_is_unchanged_by_a_start(ctest_t *test) {
    const roll_label *label;
    CHECK(test, open_with_text("lantern"));
    CHECK_EQ_I64(test, start(1), EVTEST_OK);
    label = evtest_state(&bench, "roll.label", NULL);
    CHECK(test, label != NULL);
    if (label == NULL) return;
    CHECK_EQ_U64(test, label->len, 7);
}

static void t_present_is_not_handled_by_the_module(ctest_t *test) {
    roll_present present = {.starts = 1, .system = 1};
    evtest_event event = {.kind = PRESENT_KIND, .len = sizeof present, .payload = &present, .time_us = 1};
    CHECK(test, open_with_text("lantern"));
    CHECK_EQ_I64(test, evtest_deliver(&bench, &event), EVTEST_NOT_HANDLED);
}

static void t_started_with_a_wrong_length_is_invalid(ctest_t *test) {
    unsigned char bytes[16] = {0};
    evtest_event event = {.kind = EV_KIND_STARTED, .len = 7, .payload = bytes, .time_us = 1};
    CHECK(test, open_with_text("lantern"));
    CHECK_EQ_I64(test, evtest_deliver(&bench, &event), EVTEST_INVALID);
    event.len = 9;
    CHECK_EQ_I64(test, evtest_deliver(&bench, &event), EVTEST_INVALID);
}

CTEST_SUITE("roll",
            {"started_emits_one_present_with_starts_system_base_and_label",
             t_started_emits_one_present_with_starts_system_base_and_label},
            {"present_carries_the_cause_and_the_time_of_the_started_input",
             t_present_carries_the_cause_and_the_time_of_the_started_input},
            {"present_bytes_are_pinned_exactly", t_present_bytes_are_pinned_exactly},
            {"empty_label_emits_a_present_without_tail", t_empty_label_emits_a_present_without_tail},
            {"label_of_exactly_thirty_two_is_emitted_whole", t_label_of_exactly_thirty_two_is_emitted_whole},
            {"label_of_thirty_three_emits_nothing", t_label_of_thirty_three_emits_nothing},
            {"label_of_the_largest_length_emits_nothing", t_label_of_the_largest_length_emits_nothing},
            {"stored_started_is_handled_like_a_fresh_one", t_stored_started_is_handled_like_a_fresh_one},
            {"started_with_unknown_time_is_handled", t_started_with_unknown_time_is_handled},
            {"largest_start_count_is_copied", t_largest_start_count_is_copied},
            {"second_start_replaces_the_outputs_of_the_first", t_second_start_replaces_the_outputs_of_the_first},
            {"label_selector_holds_the_initial_label", t_label_selector_holds_the_initial_label},
            {"label_selector_is_unchanged_by_a_start", t_label_selector_is_unchanged_by_a_start},
            {"present_is_not_handled_by_the_module", t_present_is_not_handled_by_the_module},
            {"started_with_a_wrong_length_is_invalid", t_started_with_a_wrong_length_is_invalid})
