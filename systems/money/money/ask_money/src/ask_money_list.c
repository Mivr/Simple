#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "systems/money/money/ask_money/src/ask_money_glue.h"

static const char *const ask_money_list_names[] = {"from_date", "to_date", "offset"};

static const args_field ask_money_from_field = {
    .name = "from_date", .missing = "from_date: required.",
    .wrong = "from_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field ask_money_to_field = {
    .name = "to_date", .missing = "to_date: required.",
    .wrong = "to_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field ask_money_offset_field = {.name = "offset", .missing = NULL,
                                                  .wrong = "offset: give a whole number from 0 to 62.", .bad = NULL,
                                                  .low = 0, .high = ASK_MONEY_NIGHTS_MAX};

static void ask_money_range(args_reader *reader, int32_t first_night, int32_t last_night) {
    int32_t nights = 0;
    if (args_failing(reader)) return;
    if (last_night < first_night) {
        args_fail(reader, "to_date: must not be before from_date.");
        return;
    }
    nights = last_night - first_night + 1;
    if (nights <= ASK_MONEY_NIGHTS_MAX) return;
    args_fail(reader, "from_date, to_date: the range holds ");
    core_buf_put_u64(reader->text, (uint64_t)nights);
    core_buf_put_str(reader->text, core_str_from_cstr(" nights; at most "));
    core_buf_put_u64(reader->text, ASK_MONEY_NIGHTS_MAX);
    core_buf_put_char(reader->text, '.');
}

void ask_money_list(const ask_money_run *run) {
    money_answered_money answered = {.outcome = MONEY_OUTCOME_READ};
    int64_t offset = 0;
    ask_money_known(run, ask_money_list_names, 3);
    (void)argday_day_2000(run->reader, &ask_money_from_field, &answered.first_night);
    (void)argday_day_2000(run->reader, &ask_money_to_field, &answered.last_night);
    ask_money_range(run->reader, answered.first_night, answered.last_night);
    (void)args_i64(run->reader, &ask_money_offset_field, &offset);
    answered.offset = (uint16_t)offset;
    ask_money_close(run, &answered);
}
