#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/crash_steps.h"

enum { FILE_COPY_BYTES = 256 * 1024, EXTRA_REQUEST = 250 };

typedef void (*inbox_damage_fn)(evinbox *inbox);

typedef struct stop {
    evhost_rc result;
    bool open;
    bool lock_free;
    bool file_unchanged;
    bool steps_unchanged;
    uint32_t delivered;
} stop;

static unsigned char before[FILE_COPY_BYTES];
static unsigned char after[FILE_COPY_BYTES];
static uint64_t before_size;
static exit_crash_findings findings;
static stop stopped;

static bool file_unchanged(void) {
    uint64_t size = 0;
    if (!exit_file_read(after, sizeof after, &size)) return false;
    return size == before_size && memcmp(before, after, (size_t)size) == 0;
}

static void damage_and_stop(inbox_damage_fn damage, bool by_push) {
    demo_load_ask extra = exit_ask_of(EXTRA_REQUEST, 1, 1);
    uint64_t steps;
    uint32_t delivered;
    exit_reset();
    (void)exit_open_app(&demo_application, NULL);
    (void)exit_push_all(exit_scenario, EXIT_ASKS);
    (void)exit_file_read(before, sizeof before, &before_size);
    steps = simfs_steps(&exit_fs);
    delivered = exit_outlet.count;
    damage(&exit_host.inboxes[DEMO_KIOSK]);
    stopped.result = by_push ? exit_push(&extra) : evhost_run(&exit_host, NULL);
    stopped.open = evhost_is_open(&exit_host);
    stopped.lock_free = exit_lock_free();
    stopped.file_unchanged = file_unchanged();
    stopped.steps_unchanged = simfs_steps(&exit_fs) == steps;
    stopped.delivered = exit_outlet.count - delivered;
}

static uint32_t stop_wrong(const stop *seen) {
    uint32_t wrong = seen->result != EVHOST_DAMAGED ? 1u : 0u;
    wrong |= seen->open || !seen->lock_free ? 2u : 0u;
    wrong |= !seen->file_unchanged || !seen->steps_unchanged ? 4u : 0u;
    wrong |= seen->delivered != 0 ? 8u : 0u;
    return wrong;
}

static void expect_stop_and_sound_reopen(ctest_t *test, inbox_damage_fn damage) {
    for (uint32_t path = 0; path < 2u; path++) {
        damage_and_stop(damage, path == 1u);
        CHECK_EQ_U64(test, stop_wrong(&stopped), 0);
        exit_second_process(&findings);
        CHECK_EQ_U64(test, findings.torn_bytes, 0);
        CHECK_EQ_U64(test, findings.repushed, EXIT_ASKS);
        crash_expect_sound(test, &findings);
    }
}

static void first_unaligned(evinbox *inbox) {
    inbox->first = 4;
}

static void first_past_cap(evinbox *inbox) {
    inbox->first = inbox->cap + 8u;
}

static void end_past_cap(evinbox *inbox) {
    inbox->end = inbox->cap + 8u;
}

static void end_unaligned(evinbox *inbox) {
    inbox->end -= 4u;
}

static void entries_above_max(evinbox *inbox) {
    inbox->entries = inbox->max_entries + 1u;
}

static void entries_zero_with_bytes_waiting(evinbox *inbox) {
    inbox->entries = 0;
}

static void stored_kind_zero(evinbox *inbox) {
    inbox->bytes[inbox->first] = 0;
    inbox->bytes[inbox->first + 1u] = 0;
}

static void stored_reserved_set(evinbox *inbox) {
    inbox->bytes[inbox->first + 2u] = 1;
}

static void stored_len_past_end(evinbox *inbox) {
    uint32_t length = inbox->cap;
    memcpy(inbox->bytes + inbox->first + 4u, &length, sizeof length);
}

static void t_damaged_inbox_fields_stop_the_host_and_reopen_sound(ctest_t *test) {
    expect_stop_and_sound_reopen(test, first_unaligned);
    expect_stop_and_sound_reopen(test, first_past_cap);
    expect_stop_and_sound_reopen(test, end_past_cap);
    expect_stop_and_sound_reopen(test, end_unaligned);
    expect_stop_and_sound_reopen(test, entries_above_max);
    expect_stop_and_sound_reopen(test, entries_zero_with_bytes_waiting);
}

static void t_damaged_inbox_entry_stops_the_host_and_reopens_sound(ctest_t *test) {
    expect_stop_and_sound_reopen(test, stored_kind_zero);
    expect_stop_and_sound_reopen(test, stored_reserved_set);
    expect_stop_and_sound_reopen(test, stored_len_past_end);
}

static void t_damaged_inbox_check_changed_file_is_caught(ctest_t *test) {
    damage_and_stop(entries_above_max, false);
    CHECK_EQ_U64(test, stop_wrong(&stopped), 0);
    before[before_size - 1u] = (unsigned char)(before[before_size - 1u] ^ 0x01u);
    CHECK(test, exit_file_write(before, before_size));
    before[before_size - 1u] = (unsigned char)(before[before_size - 1u] ^ 0x01u);
    stopped.file_unchanged = file_unchanged();
    CHECK_EQ_U64(test, stop_wrong(&stopped), 4);
    stopped.delivered = 1;
    CHECK_EQ_U64(test, stop_wrong(&stopped), 12);
}

CTEST_SUITE("damaged_inbox",
            {"damaged_inbox_fields_stop_the_host_and_reopen_sound", t_damaged_inbox_fields_stop_the_host_and_reopen_sound},
            {"damaged_inbox_entry_stops_the_host_and_reopens_sound", t_damaged_inbox_entry_stops_the_host_and_reopens_sound},
            {"damaged_inbox_check_changed_file_is_caught", t_damaged_inbox_check_changed_file_is_caught})
