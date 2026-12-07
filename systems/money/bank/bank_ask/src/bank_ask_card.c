#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

static const char *const bank_ask_card_names[] = {"date", "from_date", "to_date", "offset"};

static const args_field bank_ask_date_field = {
    .name = "date", .missing = NULL, .wrong = "date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.",
    .bad = NULL, .low = 0, .high = 0};

static const args_field bank_ask_from_field = {
    .name = "from_date", .missing = NULL,
    .wrong = "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field bank_ask_to_field = {
    .name = "to_date", .missing = NULL,
    .wrong = "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field bank_ask_card_offset_field = {.name = "offset", .missing = NULL,
                                                      .wrong = "offset: give a whole number from 0 to 1024.",
                                                      .bad = NULL, .low = 0, .high = BANK_PAYMENTS_OFFSET_MAX};

_Static_assert(ARGDAY_DAY_2000_FIRST == BANK_DAY_MIN && ARGDAY_DAY_2000_LAST == BANK_DAY_MAX,
               "the date texts name the days of the catalog");

typedef struct bank_ask_card_query {
    int32_t night;
    int32_t from_night;
    int32_t to_night;
    args_rc dated;
    args_rc from_given;
    args_rc to_given;
} bank_ask_card_query;

static int32_t bank_ask_night_kept(int32_t night) {
    if (night < 0) return 0;
    return night > BANK_DAY_MAX ? BANK_DAY_MAX : night;
}

static void bank_ask_default_range(int32_t tonight, bank_ask_card_query *query) {
    bool from_given = query->from_given == ARGS_GIVEN;
    bool to_given = query->to_given == ARGS_GIVEN;
    if (from_given && !to_given) {
        query->to_night = query->from_night + BANK_ASK_DEFAULT_SPAN;
        if (query->from_night <= tonight && query->to_night > tonight) query->to_night = tonight;
    } else if (!from_given && to_given) {
        query->from_night = query->to_night - BANK_ASK_DEFAULT_SPAN;
    } else if (!from_given) {
        query->to_night = tonight;
        query->from_night = tonight - BANK_ASK_DEFAULT_SPAN;
    }
}

static void bank_ask_range_kept(bank_ask_card_query *query) {
    if (query->from_night < BANK_DAY_MIN) query->from_night = BANK_DAY_MIN;
    if (query->to_night > BANK_DAY_MAX) query->to_night = BANK_DAY_MAX;
}

static void bank_ask_card_range(const bank_ask_run *run, bank_ask_card_query *query) {
    if (args_failing(run->reader)) return;
    if (query->dated == ARGS_GIVEN) {
        if (query->from_given == ARGS_GIVEN || query->to_given == ARGS_GIVEN) {
            args_fail(run->reader, "date: give either date or from_date and to_date.");
        }
        return;
    }
    bank_ask_default_range(bank_ask_night_kept(run->tonight), query);
    bank_ask_range_kept(query);
    if (query->to_night < query->from_night) {
        args_fail(run->reader, "to_date: must not be before from_date.");
    } else if (query->to_night - query->from_night >= BANK_ASK_RANGE_NIGHTS_MAX) {
        args_fail(run->reader, "to_date: give at most 62 nights from from_date.");
    }
}

void bank_ask_card_income(const bank_ask_run *run) {
    bank_answered_card answered = {.outcome = BANK_OUTCOME_READ};
    bank_ask_card_query query = {.night = 0, .from_night = 0, .to_night = 0};
    uint64_t offset = 0;
    bank_ask_known(run, bank_ask_card_names, 4);
    query.dated = argday_day_2000(run->reader, &bank_ask_date_field, &query.night);
    query.from_given = argday_day_2000(run->reader, &bank_ask_from_field, &query.from_night);
    query.to_given = argday_day_2000(run->reader, &bank_ask_to_field, &query.to_night);
    bank_ask_card_range(run, &query);
    (void)args_u64(run->reader, &bank_ask_card_offset_field, &offset);
    if (bank_ask_refused(run)) return;
    if (query.dated == ARGS_GIVEN) {
        answered.night = query.night;
    } else {
        answered.from_day = query.from_night;
        answered.to_day = query.to_night;
    }
    answered.offset = (uint32_t)offset;
    bank_ask_answer_card(run, &answered);
}
