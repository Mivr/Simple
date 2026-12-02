#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "lib/mod/roll/catalog/roll_catalog.h"

enum { OPENS = 3 };

static exit_states hosted;

static uint32_t present_of(uint32_t count, uint16_t system, uint16_t kind, uint64_t starts) {
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        roll_present present;
        if (record->type != RAWFILE_EVENT || record->system != system || record->kind != kind) continue;
        memcpy(&present, record->payload, sizeof present);
        if (present.starts == starts) return index;
    }
    return EXIT_NOT_FOUND;
}

static void expect_pair_differs_only_in_system_and_label(ctest_t *test, uint32_t count, uint64_t starts) {
    uint32_t kiosk = present_of(count, DEMO_KIOSK, DESK_ROLL_PRESENT, starts);
    uint32_t tally = present_of(count, DEMO_TALLY, COUNTS_ROLL_PRESENT, starts);
    roll_present kiosk_present;
    roll_present tally_present;
    CHECK(test, kiosk != EXIT_NOT_FOUND && tally != EXIT_NOT_FOUND);
    if (kiosk == EXIT_NOT_FOUND || tally == EXIT_NOT_FOUND) return;
    memcpy(&kiosk_present, exit_records[kiosk].payload, sizeof kiosk_present);
    memcpy(&tally_present, exit_records[tally].payload, sizeof tally_present);
    CHECK_EQ_U64(test, kiosk_present.system, DEMO_KIOSK + 1u);
    CHECK_EQ_U64(test, tally_present.system, DEMO_TALLY + 1u);
    CHECK_EQ_U64(test, kiosk_present.base, tally_present.base);
    CHECK_EQ_U64(test, kiosk_present.reserved, tally_present.reserved);
    CHECK_EQ_MEM(test, exit_records[kiosk].payload + sizeof kiosk_present, kiosk_present.label_bytes, "kiosk desk", 10);
    CHECK_EQ_MEM(test, exit_records[tally].payload + sizeof tally_present, tally_present.label_bytes, "tally", 5);
}

static void t_every_start_is_announced_by_both_instances(ctest_t *test) {
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    CHECK(test, exit_host_states(&exit_host, &hosted));
    CHECK_EQ_U64(test, hosted.roster.presents[0], 1);
    CHECK_EQ_U64(test, hosted.roster.presents[1], 1);
    for (uint32_t open = 1; open < OPENS; open++) {
        evhost_close(&exit_host);
        CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
        CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    }
    CHECK(test, exit_host_states(&exit_host, &hosted));
    CHECK_EQ_U64(test, hosted.roster.presents[0], OPENS);
    CHECK_EQ_U64(test, hosted.roster.presents[1], OPENS);
    evhost_close(&exit_host);
    count = exit_walk();
    for (uint64_t starts = 1; starts <= OPENS; starts++) expect_pair_differs_only_in_system_and_label(test, count, starts);
}

CTEST_SUITE("starts", {"every_start_is_announced_by_both_instances", t_every_start_is_announced_by_both_instances})
