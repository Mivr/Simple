#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "systems/money/money/ask_money/src/ask_money_glue.h"

static const char *const ask_money_set_names[] = {"date", "expected", "low", "high", "bar", "door"};

static const args_field ask_money_night_field = {
    .name = "date", .missing = "date: required.",
    .wrong = "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0, .high = 0};

static const args_field ask_money_expected_field = {
    .name = "expected", .missing = "expected: required.",
    .wrong = "expected: give euro as a number from 0 to 1000000 with at most two decimals.", .bad = NULL, .low = 0,
    .high = ASK_MONEY_CENTS_MAX};

static const args_field ask_money_low_field = {
    .name = "low", .missing = NULL, .wrong = "low: give euro as a number from 0 to 1000000 with at most two decimals.",
    .bad = NULL, .low = 0, .high = ASK_MONEY_CENTS_MAX};

static const args_field ask_money_high_field = {
    .name = "high", .missing = NULL,
    .wrong = "high: give euro as a number from 0 to 1000000 with at most two decimals.", .bad = NULL, .low = 0,
    .high = ASK_MONEY_CENTS_MAX};

static const args_field ask_money_bar_field = {
    .name = "bar", .missing = NULL, .wrong = "bar: give euro as a number from 0 to 1000000 with at most two decimals.",
    .bad = NULL, .low = 0, .high = ASK_MONEY_CENTS_MAX};

static const args_field ask_money_door_field = {
    .name = "door", .missing = NULL,
    .wrong = "door: give euro as a number from 0 to 1000000 with at most two decimals.", .bad = NULL, .low = 0,
    .high = ASK_MONEY_CENTS_MAX};

static int64_t *ask_money_place(money_forecast_put *put, uint8_t has) {
    if (has == ASK_MONEY_HAS_LOW) return &put->low_cents;
    if (has == ASK_MONEY_HAS_HIGH) return &put->high_cents;
    if (has == ASK_MONEY_HAS_BAR) return &put->bar_cents;
    return &put->door_cents;
}

static void ask_money_part(args_reader *reader, const args_field *field, uint8_t has, money_forecast_put *put) {
    int64_t cents = 0;
    if (argnum_euro_7(reader, field, &cents) != ARGS_GIVEN) return;
    put->has = (uint8_t)(put->has | has);
    *ask_money_place(put, has) = cents;
}

static void ask_money_agree(args_reader *reader, const money_forecast_put *put) {
    if (args_failing(reader)) return;
    if ((put->has & ASK_MONEY_HAS_LOW) != 0u && put->low_cents > put->expected_cents) {
        args_fail(reader, "low: must not be above expected.");
    } else if ((put->has & ASK_MONEY_HAS_HIGH) != 0u && put->high_cents < put->expected_cents) {
        args_fail(reader, "high: must not be below expected.");
    } else if (put->bar_cents + put->door_cents > put->expected_cents) {
        args_fail(reader, "bar, door: together must not be above expected.");
    }
}

void ask_money_set(const ask_money_run *run) {
    money_forecast_put put = {.call = *run->call};
    ask_money_known(run, ask_money_set_names, 6);
    (void)argday_day_2000(run->reader, &ask_money_night_field, &put.night);
    (void)argnum_euro_7(run->reader, &ask_money_expected_field, &put.expected_cents);
    ask_money_part(run->reader, &ask_money_low_field, ASK_MONEY_HAS_LOW, &put);
    ask_money_part(run->reader, &ask_money_high_field, ASK_MONEY_HAS_HIGH, &put);
    ask_money_part(run->reader, &ask_money_bar_field, ASK_MONEY_HAS_BAR, &put);
    ask_money_part(run->reader, &ask_money_door_field, ASK_MONEY_HAS_DOOR, &put);
    ask_money_agree(run->reader, &put);
    if (ask_money_refused(run)) return;
    (void)ask_money_emit_money_forecast_put(run->out, &put);
}
