#ifndef APPS_DEMO_EXIT_TESTS_EXIT_CHECK_H
#define APPS_DEMO_EXIT_TESTS_EXIT_CHECK_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/exit.h"

typedef struct exit_answer_check {
    uint32_t asks;
    uint32_t answers;
    uint32_t not_once;
    uint32_t undelivered;
    uint32_t orphans;
} exit_answer_check;

typedef struct exit_delivery_check {
    uint32_t deliveries;
    uint32_t outlets;
    uint32_t missing;
    uint32_t unsynced;
    uint32_t early;
    uint32_t doubled;
    uint32_t again_wrong;
    uint32_t undelivered;
    uint32_t effects_twice;
} exit_delivery_check;

typedef struct exit_link_check {
    uint32_t routed;
    uint32_t received;
    uint32_t mismatched;
    uint32_t pending;
    uint32_t route_counts_off;
} exit_link_check;

typedef struct exit_stamp_check {
    uint32_t routed_steps;
    uint32_t stamp_mismatches;
    uint32_t answers_checked;
    uint32_t answer_stamp_mismatches;
    uint32_t kiosk_stamp_drops;
} exit_stamp_check;

void exit_check_answers(uint32_t count, exit_answer_check *check);
uint32_t exit_answer_of(uint32_t ask_index);
uint32_t exit_check_outcomes(uint32_t count, const exit_outcome *outcomes, uint32_t expected_asks);
void exit_check_deliveries(uint32_t count, exit_delivery_check *check);
bool exit_is_outlet(const exit_record *record);
bool exit_deliveries_sound(const exit_delivery_check *check);
void exit_check_links(uint32_t count, const ev_application *application, exit_link_check *check);
void exit_check_stamps(uint32_t count, exit_stamp_check *check);
uint32_t exit_requests_missing(uint32_t count);

#endif
