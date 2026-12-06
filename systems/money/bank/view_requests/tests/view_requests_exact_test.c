#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

enum { REQUESTS = 56, BUDGET = 24000, RESERVE = 128, BASE = 100, PAD_MAX = 40 };

static const char long_friendly[] = "Friendly name of the beneficiary number one, 52 chr";
static const char person_name[] = "Ana Petrova-Ivanova-Kolev-Georgieva-Dimitrova-Stoyanova-Long";
static const char long_name[] = "Registered name of the beneficiary, long, 52 chars!!";

static size_t count_of(const char *text, const char *needle) {
    size_t count = 0;
    for (const char *cursor = strstr(text, needle); cursor != NULL; cursor = strstr(cursor + 1, needle)) count++;
    return count;
}

static size_t line_length_of(const char *text, const char *needle) {
    const char *found = strstr(text, needle);
    const char *end;
    if (found == NULL) return 0;
    while (found > text && found[-1] != '\n') found--;
    end = strchr(found, '\n');
    return end == NULL ? strlen(found) : (size_t)(end - found) + 1u;
}

static bool seed(const uint32_t *pads) {
    char reason[BASE + PAD_MAX + 1];
    rqb_new made = {.person = RQB_ANA, .iban = rqb_ice_iban, .due = "2026-12-05", .reason = reason, .cents = 1000};
    if (!rqb_open() || !rqb_person(RQB_ANA, person_name) ||
        !rqb_payee(rqb_ice_id, rqb_ice_iban, long_friendly, long_name)) {
        return false;
    }
    for (uint32_t index = 0; index < REQUESTS; index++) {
        memset(reason, 'r', BASE + pads[index]);
        reason[BASE + pads[index]] = 0;
        if (!rqb_add(&made) || !rqb_mark(index + 1u, RQB_ANA, "2026-11-30")) return false;
    }
    return true;
}

static const char *list_text(void) {
    bank_answered_requests all = rqb_list("all", 0, 0);
    bool is_error = true;
    return rqb_text(&all, "", &is_error);
}

static size_t room_of(const char *text) {
    size_t body = rqb_text_length() - line_length_of(text, " more not shown; call again");
    return (size_t)BUDGET - RESERVE - body;
}

static void spread(uint32_t *pads, size_t room, size_t listed) {
    for (size_t slot = 0; slot < listed && room > 0; slot++) {
        pads[REQUESTS - 1u - slot] = room < PAD_MAX ? (uint32_t)room : PAD_MAX;
        room -= pads[REQUESTS - 1u - slot];
    }
}

static void t_a_page_filled_to_the_last_byte_lists_its_last_request(ctest_t *test) {
    static uint32_t pads[REQUESTS];
    const char *text;
    size_t listed;
    size_t room;
    CHECK(test, seed(pads));
    text = list_text();
    listed = count_of(text, "\nRequest ");
    room = room_of(text);
    CHECK(test, listed > 20 && listed < 50 && room < 600);
    spread(pads, room, listed);
    CHECK(test, seed(pads));
    text = list_text();
    CHECK_EQ_U64(test, room_of(text), 0);
    CHECK_EQ_U64(test, count_of(text, "\nRequest "), listed);
}

static void t_a_page_one_byte_over_drops_its_last_request(ctest_t *test) {
    static uint32_t pads[REQUESTS];
    const char *text;
    size_t listed;
    CHECK(test, seed(pads));
    text = list_text();
    listed = count_of(text, "\nRequest ");
    spread(pads, room_of(text), listed);
    pads[REQUESTS - listed] += 1u;
    CHECK(test, seed(pads));
    CHECK_EQ_U64(test, count_of(list_text(), "\nRequest "), listed - 1u);
}

static void t_the_dropped_requests_are_counted_in_the_not_shown_line(ctest_t *test) {
    static uint32_t pads[REQUESTS];
    const char *text;
    char expected[64];
    size_t listed;
    CHECK(test, seed(pads));
    text = list_text();
    listed = count_of(text, "\nRequest ");
    (void)snprintf(expected, sizeof expected, "%u more not shown; call again with offset %u.\n", (unsigned)(REQUESTS - listed), (unsigned)listed);
    CHECK(test, strstr(text, expected) != NULL);
}

CTEST_SUITE("view_requests_exact",
            {"a_page_filled_to_the_last_byte_lists_its_last_request", t_a_page_filled_to_the_last_byte_lists_its_last_request},
            {"a_page_one_byte_over_drops_its_last_request", t_a_page_one_byte_over_drops_its_last_request},
            {"the_dropped_requests_are_counted_in_the_not_shown_line", t_the_dropped_requests_are_counted_in_the_not_shown_line})
