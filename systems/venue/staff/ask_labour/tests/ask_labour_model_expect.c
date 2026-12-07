#include <string.h>

#include "systems/venue/staff/ask_labour/tests/ask_labour_fuzz.h"

enum { FAILS = -1, MONTHS_MAX = 4, NIGHTS_MAX = 31 };

static const char person_wrong[] = "person: give a person id or email from people.";
static const char offset_wrong[] = "offset: give a whole number from 0 to 8192.";
static const char position_wrong[] = "position: give a position name from shifts list_positions.";

typedef struct model_judge {
    model_expect *want;
    const call_request *prefix;
    bool report;
    bool failed;
} model_judge;

static void fail_when(model_judge *judge, bool failing, const char *text) {
    if (judge->failed || !failing) return;
    ask_labour_model_text(judge->want, judge->prefix, judge->report, text);
    judge->failed = true;
}

static void expect_records(model_expect *want, const staff_answered_records *answered) {
    want->exact = true;
    want->kind = STAFF_ANSWERED_RECORDS;
    want->bytes = sizeof *answered;
    memcpy(want->payload, answered, sizeof *answered);
}

static void expect_report(model_expect *want, const staff_answered_report *answered) {
    want->exact = true;
    want->kind = STAFF_ANSWERED_REPORT;
    want->bytes = sizeof *answered;
    memcpy(want->payload, answered, sizeof *answered);
}

static int32_t months_between(int32_t first, int32_t last) {
    int32_t counted = 0;
    while (first < last && counted <= MONTHS_MAX) {
        first = model_month_next(first);
        counted++;
    }
    return counted;
}

static void expect_report_tool(const model_call *call, model_judge *judge) {
    const uint8_t *picks = call->picks;
    int32_t first = model_month_text(picks[0]) == NULL ? ask_labour_model_month_first(call->today) : model_month_value(picks[0]);
    int32_t last = model_month_text(picks[1]) == NULL ? first : model_month_value(picks[1]);
    staff_answered_report answered = {.call = *judge->prefix, .outcome = STAFF_OUTCOME_READ, .from_day = first,
                                      .to_day = model_month_next(last) - 1};
    fail_when(judge, model_month_wrong(picks[0]), "month: give a month as YYYY-MM.");
    fail_when(judge, model_month_wrong(picks[1]), "to_month: give a month as YYYY-MM.");
    fail_when(judge, model_person_value(picks[2]) == FAILS, person_wrong);
    fail_when(judge, model_offset_value(picks[3]) == FAILS, offset_wrong);
    fail_when(judge, first == 0, "month: required.");
    fail_when(judge, last < first, "to_month: must not be before month.");
    fail_when(judge, months_between(first, last) >= MONTHS_MAX, "to_month: give at most four months from month.");
    if (judge->failed) return;
    answered.person = (uint32_t)model_person_value(picks[2]);
    answered.offset = (uint32_t)model_offset_value(picks[3]);
    expect_report(judge->want, &answered);
}

static void coverage_checks(const uint8_t *picks, model_judge *judge) {
    bool has_date = model_cover_text(0, picks[0]) != NULL;
    bool has_from = model_cover_text(1, picks[1]) != NULL;
    bool has_to = model_cover_text(2, picks[2]) != NULL;
    int32_t from = model_cover_value(1, picks[1]);
    int32_t last = model_cover_value(2, picks[2]);
    fail_when(judge, model_cover_wrong(0, picks[0]),
              "date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    fail_when(judge, model_cover_wrong(1, picks[1]),
              "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    fail_when(judge, model_cover_wrong(2, picks[2]),
              "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    fail_when(judge, model_offset_value(picks[3]) == FAILS, offset_wrong);
    fail_when(judge, has_date && (has_from || has_to), "date: give either date or from_date and to_date.");
    fail_when(judge, has_from && !has_to, "to_date: required with from_date.");
    fail_when(judge, has_to && !has_from, "from_date: required with to_date.");
    fail_when(judge, has_from && last < from, "to_date: must not be before from_date.");
    fail_when(judge, has_from && last - from >= NIGHTS_MAX, "to_date: give at most 31 nights from from_date.");
}

static void expect_coverage_tool(const model_call *call, model_judge *judge) {
    staff_answered_report answered = {.call = *judge->prefix, .outcome = STAFF_OUTCOME_READ};
    coverage_checks(call->picks, judge);
    if (judge->failed) return;
    if (model_cover_text(0, call->picks[0]) != NULL) {
        answered.from_day = model_cover_value(0, call->picks[0]);
    } else if (model_cover_text(1, call->picks[1]) != NULL) {
        answered.from_day = model_cover_value(1, call->picks[1]);
        answered.to_day = model_cover_value(2, call->picks[2]);
    }
    answered.offset = (uint32_t)model_offset_value(call->picks[3]);
    expect_report(judge->want, &answered);
}

static void expect_export_tool(const model_call *call, model_judge *judge) {
    const char *part = model_part_text(call->picks[1]);
    staff_answered_records answered = {.call = *judge->prefix, .outcome = STAFF_OUTCOME_READ};
    fail_when(judge, model_month_text(call->picks[0]) == NULL, "month: required.");
    fail_when(judge, model_month_wrong(call->picks[0]), "month: give a month as YYYY-MM.");
    fail_when(judge, part == NULL, "part: required.");
    fail_when(judge, part != NULL && strcmp(part, "\"Hours\"") == 0, "part: give schedule or hours.");
    fail_when(judge, model_offset_value(call->picks[2]) == FAILS, offset_wrong);
    if (judge->failed) return;
    answered.month_day = model_month_value(call->picks[0]);
    answered.part = strcmp(part, "\"schedule\"") == 0 ? STAFF_PART_SCHEDULE : STAFF_PART_HOURS;
    answered.offset = (uint32_t)model_offset_value(call->picks[2]);
    expect_records(judge->want, &answered);
}

static uint8_t word_index(const char *word, const char *const *words, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        if (word != NULL && strcmp(word, words[index]) == 0) return index;
    }
    return count;
}

static void expect_role_tool(const model_call *call, model_judge *judge) {
    static const char *const positions[] = {"\"Bar\"", "\"door\"", "\"BOOTH\""};
    static const char *const roles[] = {"\"none\"", "\"bar\"", "\"door\""};
    const char *position = model_position_text(call->picks[0]);
    const char *role = model_role_text(call->picks[1]);
    staff_put_role put = {.call = *judge->prefix};
    fail_when(judge, position == NULL, "position: required.");
    fail_when(judge, word_index(position, positions, 3) == 3, position_wrong);
    fail_when(judge, role == NULL, "role: required.");
    fail_when(judge, word_index(role, roles, 3) == 3, "role: give bar, door or none.");
    if (judge->failed) return;
    put.position = (uint8_t)(word_index(position, positions, 3) + 1u);
    put.role = word_index(role, roles, 3);
    judge->want->exact = true;
    judge->want->kind = STAFF_CONTRACTS_PUT_ROLE;
    judge->want->bytes = sizeof put;
    memcpy(judge->want->payload, &put, sizeof put);
}

void labour_model_expect_of(const model_call *call, const call_request *prefix, model_expect *want) {
    bool report = call->tool == STAFF_TOOL_GET_LABOUR_REPORT || call->tool == STAFF_TOOL_GET_STAFF_COVERAGE;
    model_judge judge = {.want = want, .prefix = prefix, .report = report};
    staff_answered_records listed = {.call = *prefix, .outcome = STAFF_OUTCOME_READ};
    memset(want, 0, sizeof *want);
    fail_when(&judge, call->stray, "unknown argument: zz.");
    if (judge.failed) return;
    if (call->tool == STAFF_TOOL_LIST_CONTRACTS) expect_records(want, &listed);
    if (call->tool == STAFF_TOOL_SET_ROLE) expect_role_tool(call, &judge);
    if (call->tool == STAFF_TOOL_GET_LABOUR_REPORT) expect_report_tool(call, &judge);
    if (call->tool == STAFF_TOOL_GET_STAFF_COVERAGE) expect_coverage_tool(call, &judge);
    if (call->tool == STAFF_TOOL_EXPORT_SCHEDULE) expect_export_tool(call, &judge);
}
