#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

static const char *const bank_ask_wallet_names[] = {"include_archived", "from_date", "to_date"};

static const args_field bank_ask_archived_field = {.name = "include_archived", .missing = NULL,
                                                   .wrong = "include_archived: give true or false.", .bad = NULL,
                                                   .low = 0, .high = 0};

static const args_field bank_ask_wallet_from_field = {
    .name = "from_date", .missing = NULL,
    .wrong = "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field bank_ask_wallet_to_field = {
    .name = "to_date", .missing = NULL,
    .wrong = "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static int32_t bank_ask_today_kept(int32_t today) {
    if (today < 0) return 0;
    return today > BANK_DAY_MAX ? BANK_DAY_MAX : today;
}

static uint8_t bank_ask_dates_given(args_rc from_given, args_rc to_given) {
    uint8_t given = 0;
    if (from_given == ARGS_GIVEN) given = (uint8_t)(given | BANK_DATES_FROM);
    if (to_given == ARGS_GIVEN) given = (uint8_t)(given | BANK_DATES_TO);
    return given;
}

void bank_ask_wallet(const bank_ask_run *run) {
    bank_answered_card answered = {.outcome = BANK_OUTCOME_READ, .from_day = BANK_DAY_MIN};
    bool archived = false;
    args_rc from_given = ARGS_ABSENT;
    args_rc to_given = ARGS_ABSENT;
    answered.to_day = bank_ask_today_kept(run->today);
    bank_ask_known(run, bank_ask_wallet_names, 3);
    (void)args_bool(run->reader, &bank_ask_archived_field, &archived);
    from_given = argday_day_2000(run->reader, &bank_ask_wallet_from_field, &answered.from_day);
    to_given = argday_day_2000(run->reader, &bank_ask_wallet_to_field, &answered.to_day);
    if (!args_failing(run->reader) && answered.to_day < answered.from_day) {
        args_fail(run->reader, "to_date: must not be before from_date.");
    }
    if (bank_ask_refused(run)) return;
    answered.include_archived = archived ? 1u : 0u;
    answered.dates_given = bank_ask_dates_given(from_given, to_given);
    bank_ask_answer_card(run, &answered);
}
