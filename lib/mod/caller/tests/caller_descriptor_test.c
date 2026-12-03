#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/tests/caller_bench.h"

enum { KNOWN_SLOT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, GONE_SLOT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1 };

static void t_the_descriptor_is_named_caller_directory(ctest_t *test) {
    CHECK_EQ_STR(test, caller_module.name, "caller.directory");
}

static void t_the_module_has_no_handler_no_read_and_no_scratch(ctest_t *test) {
    CHECK_EQ_U64(test, caller_module.handler_count, 0);
    CHECK(test, caller_module.handlers == NULL);
    CHECK_EQ_U64(test, caller_module.read_count, 0);
    CHECK_EQ_U64(test, caller_module.scratch_bytes, 0);
}

static void t_the_slots_are_known_then_gone(ctest_t *test) {
    CHECK_EQ_U64(test, caller_module.slot_count, 2);
    CHECK(test, caller_module.slots[0] == &caller_known_entry);
    CHECK(test, caller_module.slots[1] == &caller_gone_entry);
}

static void t_one_selector_folds_known_gone_and_started(ctest_t *test) {
    const ev_selector *selector = &caller_module.selectors[0];
    CHECK_EQ_U64(test, caller_module.selector_count, 1);
    CHECK_EQ_STR(test, selector->name, "caller.emails");
    CHECK_EQ_U64(test, selector->fold_count, 3);
    CHECK_EQ_U64(test, selector->folds[0].kind, KNOWN_SLOT);
    CHECK(test, selector->folds[0].entry == &caller_known_entry);
    CHECK_EQ_U64(test, selector->folds[0].least, CALLER_KNOWN_BYTES);
    CHECK_EQ_U64(test, selector->folds[1].kind, GONE_SLOT);
    CHECK(test, selector->folds[1].entry == &caller_gone_entry);
    CHECK_EQ_U64(test, selector->folds[1].least, CALLER_GONE_BYTES);
    CHECK_EQ_U64(test, selector->folds[2].kind, EV_KIND_STARTED);
    CHECK(test, selector->folds[2].entry == &ev_rt_started_entry);
}

static void t_the_selector_is_the_whole_state(ctest_t *test) {
    CHECK_EQ_U64(test, caller_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, caller_module.selectors[0].bytes, sizeof(caller_emails));
    CHECK_EQ_U64(test, caller_module.state_bytes, sizeof(caller_state));
}

static void t_the_layout_the_reader_scans_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(caller_emails), 18448);
    CHECK_EQ_U64(test, offsetof(caller_emails, count), 0);
    CHECK_EQ_U64(test, offsetof(caller_emails, entries), 16);
    CHECK_EQ_U64(test, sizeof(caller_entry), 72);
    CHECK_EQ_U64(test, offsetof(caller_entry, person), 0);
    CHECK_EQ_U64(test, offsetof(caller_entry, email_bytes), 4);
    CHECK_EQ_U64(test, offsetof(caller_entry, email), 6);
    CHECK_EQ_U64(test, CALLER_EMAILS_CAP, 256);
    CHECK_EQ_U64(test, CALLER_ENTRY_EMAIL_MAX, 64);
    CHECK_EQ_U64(test, sizeof(((caller_entry *)0)->email), 64);
}

static void t_a_new_directory_is_zero_bytes_and_finds_nobody(ctest_t *test) {
    static const caller_emails zero;
    CHECK(test, caller_bench_open());
    CHECK(test, memcmp(caller_bench_emails(), &zero, sizeof zero) == 0);
    CHECK_EQ_U64(test, caller_bench_find_text("ada@club.example"), CALLER_BENCH_NOBODY);
}

static void t_the_selector_is_found_by_name_on_the_bench(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, caller_bench_open());
    CHECK(test, evtest_state(&caller_bench_kit()->bench, "caller.emails", &bytes) != NULL);
    CHECK_EQ_U64(test, bytes, sizeof(caller_emails));
}

CTEST_SUITE("caller_descriptor",
            {"the_descriptor_is_named_caller_directory", t_the_descriptor_is_named_caller_directory},
            {"the_module_has_no_handler_no_read_and_no_scratch", t_the_module_has_no_handler_no_read_and_no_scratch},
            {"the_slots_are_known_then_gone", t_the_slots_are_known_then_gone},
            {"one_selector_folds_known_gone_and_started", t_one_selector_folds_known_gone_and_started},
            {"the_selector_is_the_whole_state", t_the_selector_is_the_whole_state},
            {"the_layout_the_reader_scans_is_pinned", t_the_layout_the_reader_scans_is_pinned},
            {"a_new_directory_is_zero_bytes_and_finds_nobody", t_a_new_directory_is_zero_bytes_and_finds_nobody},
            {"the_selector_is_found_by_name_on_the_bench", t_the_selector_is_found_by_name_on_the_bench})
