#include "systems/club/staff/labourtool/src/labourtool_internal.h"

static const char *const object_names[] = {"contract", "role", "schedule"};

static const char *const rule_words[LABOURTOOL_RULES] = {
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

const char *labourtool_rule_word(uint8_t rule) {
    if (rule == 0 || rule >= LABOURTOOL_RULES) return "UNKNOWN_RULE";
    return rule_words[rule];
}

const char *labourtool_kind_word(uint8_t kind) {
    if (kind >= sizeof kind_words / sizeof kind_words[0]) return "none";
    return kind_words[kind];
}

static void put_full(core_buf_t *text, labourtool_object_t object) {
    if (object == LABOURTOOL_OBJECT_SCHEDULE) {
        labourtool_put(text, "the schedule store is full (240 approvals, 8192 rows)");
        return;
    }
    labourtool_put(text, "the list of contracts is full (64)");
}

void labourtool_put_words(core_buf_t *text, labourtool_object_t object, uint8_t reason) {
    switch (reason) {
    case CONTRACTS_REJECT_BAD_FIELD:
        labourtool_put(text, "the ");
        labourtool_put(text, object_names[object]);
        labourtool_put(text, " is not valid (a field outside its limits)");
        return;
    case CONTRACTS_REJECT_BAD_DATE:
        labourtool_put(text, "the dates are not valid (end_date before start_date, or a day outside its range)");
        return;
    case CONTRACTS_REJECT_UNKNOWN: labourtool_put(text, "the person, contract or position is not known"); return;
    case CONTRACTS_REJECT_FIXED:
        labourtool_put(text, "the person of a contract cannot change; add a new contract");
        return;
    case CONTRACTS_REJECT_FULL: put_full(text, object); return;
    case CONTRACTS_REJECT_STAGING: labourtool_put(text, "the shifts changed while approving"); return;
    default: break;
    }
    labourtool_put(text, "the change is not valid (reason ");
    core_buf_put_u64(text, reason);
    core_buf_put_char(text, ')');
}

static bool holds_semicolon(core_str_t written, size_t from) {
    size_t position;
    for (position = from; position < written.len; position++) {
        if (written.ptr[position] == ';') return true;
    }
    return false;
}

static bool close_refusal(core_buf_t *text, size_t start, const char *done) {
    labourtool_put(text, holds_semicolon(core_buf_str(text), start) ? ". Nothing " : "; nothing ");
    labourtool_put(text, done);
    return labourtool_fail(text, ".");
}

bool labourtool_refuse(core_buf_t *text, labourtool_object_t object, uint8_t reason, const char *done) {
    size_t start;
    labourtool_put(text, "Refused: ");
    start = core_buf_len(text);
    labourtool_put_words(text, object, reason);
    return close_refusal(text, start, done);
}

bool labourtool_not_recorded(core_buf_t *text, const char *done) {
    labourtool_put(text, "Not ");
    labourtool_put(text, done);
    return labourtool_fail(text, ": the change could not be recorded.");
}
