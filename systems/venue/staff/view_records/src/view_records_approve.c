#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_records/src/view_records_glue.h"

static const char view_records_changed[] = "Not approved: the shifts changed while approving; call again.\n";

void view_records_fill_approve(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    const staff_answered_records *event = view_subject->answered;
    rows_begin(builder, VIEW_RECORDS_SHAPE_HEAD);
    rows_literal(builder, "Approved the schedule of ");
    words_put_month(builder, VIEW_RECORDS_KEY_DAY, event->month_day);
    rows_literal(builder, ": ");
    words_put_count(builder, VIEW_RECORDS_KEY_COUNT, event->shifts, &(words_noun){"shift, ", "shifts, "});
    words_put_hours_minutes(builder, VIEW_RECORDS_KEY_TIME, event->minutes);
    rows_literal(builder, " planned.\n");
    if (event->late != 0u) rows_literal(builder, "Approved after the month started.\n");
}

static void view_records_put_findings(rows *builder, const view_records_subject *subject, size_t count) {
    const contracts_finding *findings = subject->scratch->findings;
    for (size_t index = 0; index < count; index++) {
        rows_begin(builder, VIEW_RECORDS_SHAPE_LINE);
        rows_literal(builder, "- ");
        rows_literal(builder, view_records_rule_word(findings[index].rule));
        rows_literal(builder, " ");
        view_records_put_person(builder, subject, findings[index].person);
        rows_literal(builder, " ");
        view_records_put_finding_when(builder, subject, &findings[index]);
        rows_literal(builder, "\n");
    }
}

static void view_records_put_broken_rules(rows *builder, const view_records_subject *subject, size_t count,
                                          uint32_t rules_broken) {
    rows_literal(builder, "Refused: the schedule of ");
    words_put_month(builder, VIEW_RECORDS_KEY_DAY, subject->answered->month_day);
    rows_literal(builder, " breaks ");
    words_put_count(builder, VIEW_RECORDS_KEY_COUNT, rules_broken, &(words_noun){"rule", "rules"});
    rows_literal(builder, "; nothing approved.\n");
    view_records_put_findings(builder, subject, count);
}

static void view_records_put_unplanned(rows *builder, const view_records_subject *subject) {
    contracts_print print;
    if (!contracts_fingerprint(&subject->world, subject->answered->month_day, &print)) {
        view_records_put_not_recorded(builder, "approved");
        return;
    }
    if (print.shifts != 0u) {
        rows_literal(builder, view_records_changed);
        return;
    }
    rows_literal(builder, "Refused: ");
    words_put_month(builder, VIEW_RECORDS_KEY_DAY, subject->answered->month_day);
    rows_literal(builder, " has no planned shift of a declared person; nothing approved.\n");
}

static void view_records_put_state_refusal(rows *builder, const view_records_subject *subject) {
    uint32_t rules_broken = 0;
    size_t count = view_records_blocking(subject, subject->answered->month_day, &rules_broken);
    if (count > 0) {
        view_records_put_broken_rules(builder, subject, count, rules_broken);
        return;
    }
    view_records_put_unplanned(builder, subject);
}

void view_records_fill_approve_refused(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->reason;
    if (reason == 0) {
        view_records_put_state_refusal(builder, view_subject);
    } else if (reason == STAFF_CONTRACT_REASON_STAGING) {
        rows_literal(builder, view_records_changed);
    } else {
        view_records_put_refusal(builder, view_subject, "approved");
    }
}
