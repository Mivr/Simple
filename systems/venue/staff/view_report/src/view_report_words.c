#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_report/src/view_report_glue.h"

enum { RULE_WORDS = 16 };

static const char *const rule_words[RULE_WORDS] = {
    NULL,
    "SHIFT_TOO_LONG",
    "REST_SHORT",
    "WEEKLY_REST_SHORT",
    "WEEK_TOO_LONG",
    "ABOVE_NORM",
    "BELOW_NORM",
    "OUTSIDE_CONTRACT",
    "NO_MEDICAL",
    "NOT_REGISTERED",
    "NOT_DECLARED",
    "CIVIL_ON_SHIFT",
    "NOT_APPROVED",
    "TIMES_NOT_CONFIRMED",
    "APPROVED_LATE",
    "CHANGED_SINCE_APPROVAL",
};

static const char *const kind_words[] = {"none", "part_time", "full_time", "owner", "civil"};

const char *view_report_rule_word(uint8_t rule) {
    if (rule == 0 || rule >= RULE_WORDS) return "UNKNOWN_RULE";
    return rule_words[rule];
}

const char *view_report_kind_word(uint8_t kind) {
    if (kind >= sizeof kind_words / sizeof kind_words[0]) return "none";
    return kind_words[kind];
}

static void put_daily(rows *builder, const staff_contract *contract) {
    if (contract->daily_minutes == 0) {
        rows_literal(builder, "no daily hours");
        return;
    }
    words_put_hours_minutes(builder, VIEW_REPORT_KEY_HOURS, contract->daily_minutes);
    rows_literal(builder, " a day");
}

static void put_summarised(rows *builder, const staff_contract *contract) {
    if (contract->reference_months == 0) {
        rows_literal(builder, "no summarised time");
        return;
    }
    rows_literal(builder, "summarised ");
    words_put_count(builder, VIEW_REPORT_KEY_COUNT, contract->reference_months, &(words_noun){"month", "months"});
    rows_literal(builder, " from ");
    words_put_month(builder, VIEW_REPORT_KEY_DAY, contract->period_start_day);
}

void view_report_put_terms(rows *builder, const staff_contract *contract) {
    put_daily(builder, contract);
    rows_literal(builder, ", ");
    put_summarised(builder, contract);
}
