#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/money/ask_money/src/ask_money_glue.h"

static const char *const ask_money_get_names[] = {"date", "event_id"};

static const args_field ask_money_date_field = {
    .name = "date", .missing = NULL,
    .wrong = "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0, .high = 0};

static const args_field ask_money_event_field = {.name = "event_id", .missing = NULL, .wrong = "event_id: not a UUID.",
                                                 .bad = NULL, .low = 0, .high = 0};

_Static_assert(ARGDAY_DAY_2000_FIRST == MONEY_NIGHT_MIN && ARGDAY_DAY_2000_LAST == MONEY_NIGHT_MAX,
               "the texts name the nights of the catalog");

static void ask_money_event_night(const ask_money_run *run, int32_t *night) {
    uint8_t identity[ARGTEXT_UUID_BYTES];
    const money_venue_event *entry = NULL;
    int32_t found = 0;
    if (argtext_uuid(run->reader, &ask_money_event_field, identity) != ARGS_GIVEN) return;
    entry = money_venue_event_of(run->venue, identity);
    if (entry == NULL || entry->core.brand == 0u) {
        args_fail(run->reader, "event_id: no event with this id in the calendar.");
        return;
    }
    found = money_venue_event_night(entry);
    if (found < MONEY_NIGHT_MIN || found > MONEY_NIGHT_MAX) {
        args_fail(run->reader, "event_id: the event's night is not between 2000-01-01 and 2099-12-31.");
        return;
    }
    *night = found;
}

static void ask_money_get_night(const ask_money_run *run, int32_t *night) {
    bool dated = args_value(run->reader, "date") != NULL;
    bool by_event = args_value(run->reader, "event_id") != NULL;
    if (args_failing(run->reader)) return;
    if (dated == by_event) {
        args_fail(run->reader, "give either date or event_id.");
    } else if (by_event) {
        ask_money_event_night(run, night);
    } else {
        (void)argday_day_2000(run->reader, &ask_money_date_field, night);
    }
}

void ask_money_get(const ask_money_run *run) {
    money_answered_money answered = {.outcome = MONEY_OUTCOME_READ};
    ask_money_known(run, ask_money_get_names, 2);
    ask_money_get_night(run, &answered.night);
    ask_money_close(run, &answered);
}
