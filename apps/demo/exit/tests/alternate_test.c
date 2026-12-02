#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"

enum { ALTERNATE_ASKS = 20, WIDE_GROUP_STEPS = 64 };

static demo_load_ask first_asks[ALTERNATE_ASKS];
static demo_load_ask second_asks[ALTERNATE_ASKS];

static void build_asks(void) {
    for (uint32_t index = 0; index < ALTERNATE_ASKS; index++) {
        first_asks[index] = exit_ask_of(index, 1u + index, 10);
        second_asks[index] = exit_ask_of(ALTERNATE_ASKS + index, 1u + index, 20);
    }
}

static uint32_t last_open(uint32_t count) {
    for (uint32_t index = count; index > 0; index--) {
        if (exit_records[index - 1u].type == RAWFILE_OPEN) return index - 1u;
    }
    return EXIT_NOT_FOUND;
}

static bool kiosk_input(const exit_record *record) {
    return record->system == DEMO_KIOSK && record->cause == 0 && record->kind != EV_KIND_STARTED;
}

static bool out_of_turn(bool ask, uint32_t asks_taken, uint32_t position) {
    if (asks_taken >= ALTERNATE_ASKS) return ask;
    return ask != (position % 2u == 0);
}

static uint32_t kiosk_inputs_alternating(uint32_t count, uint32_t *asks_taken) {
    uint32_t position = 0;
    uint32_t breaks = 0;
    *asks_taken = 0;
    for (uint32_t index = last_open(count) + 1u; index < count; index++) {
        const exit_record *record = &exit_records[index];
        bool ask = record->type == RAWFILE_EVENT && record->kind == DESK_ASK;
        if (!kiosk_input(record)) continue;
        if (out_of_turn(ask, *asks_taken, position)) breaks++;
        *asks_taken += ask ? 1u : 0u;
        position++;
    }
    return breaks;
}

static void t_link_and_inbox_alternate(ctest_t *test) {
    evhost_config config = exit_config(&demo_application);
    uint32_t count;
    uint32_t asks_taken = 0;
    build_asks();
    exit_reset();
    config.group_steps = WIDE_GROUP_STEPS;
    CHECK_EQ_I64(test, exit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, exit_push_all(first_asks, ALTERNATE_ASKS), ALTERNATE_ASKS);
    CHECK_EQ_I64(test, evhost_run(&exit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&exit_host, NULL), EVHOST_OK);
    evhost_close(&exit_host);
    count = exit_walk();
    CHECK_EQ_U64(test, exit_count_kind(count, DEMO_TALLY, COUNTS_ADDED), ALTERNATE_ASKS);
    CHECK_EQ_U64(test, exit_count_kind(count, DEMO_KIOSK, KIOSK_FOREIGN_COUNTS_ADDED), 0);
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, exit_push_all(second_asks, ALTERNATE_ASKS), ALTERNATE_ASKS);
    CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    count = exit_walk();
    CHECK_EQ_U64(test, kiosk_inputs_alternating(count, &asks_taken), 0);
    CHECK_EQ_U64(test, asks_taken, ALTERNATE_ASKS);
    CHECK_EQ_U64(test, exit_count_kind(count, DEMO_KIOSK, KIOSK_FOREIGN_COUNTS_ADDED), 2u * ALTERNATE_ASKS);
}

CTEST_SUITE("alternate", {"link_and_inbox_alternate", t_link_and_inbox_alternate})
