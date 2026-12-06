#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

static uint32_t declared_people(const view_report_run *run) {
    uint32_t count = 0;
    uint32_t person = view_report_next_declared(run->subject, 0, &run->range);
    while (person != 0) {
        count++;
        person = view_report_next_declared(run->subject, person, &run->range);
    }
    return count;
}

static void put_person_head(view_report_run *run) {
    const staff_contract *contract = view_report_contract_in(run->subject, run->person, &run->range);
    rows_literal(run->builder, ", ");
    view_report_put_person(run->builder, run->subject, run->person);
    rows_literal(run->builder, ": ");
    if (contract == NULL) {
        rows_literal(run->builder, "not declared in ");
        view_report_put_range(run->builder, &run->range);
    } else {
        rows_literal(run->builder, view_report_kind_word(contract->kind));
        rows_literal(run->builder, " ");
        view_report_put_terms(run->builder, contract);
    }
    rows_literal(run->builder, ".\n");
}

static void put_head(view_report_run *run) {
    rows_begin(run->builder, VIEW_REPORT_SHAPE_HEAD);
    rows_literal(run->builder, "Labour report ");
    view_report_put_range(run->builder, &run->range);
    if (run->person != 0) {
        put_person_head(run);
        return;
    }
    rows_literal(run->builder, ": ");
    words_put_count(run->builder, VIEW_REPORT_KEY_COUNT, declared_people(run), &(words_noun){"declared person.", "declared people."});
    rows_literal(run->builder, "\n");
}

static bool unchanged_since(const view_report_subject *subject, const staff_approval *approval) {
    contracts_print *print = &subject->scratch->print;
    if (!contracts_fingerprint(&subject->world, approval->month_day, print)) return false;
    return print->shifts == approval->shifts && print->hash == approval->hash;
}

static void view_report_put_approved_on(view_report_run *run, int32_t month) {
    int32_t approved_on = contracts_approved_on(run->subject->book, month);
    if (approved_on == 0) return;
    words_put_date(run->builder, VIEW_REPORT_KEY_DAY, approved_on);
    rows_literal(run->builder, " ");
}

static void put_schedule(view_report_run *run, int32_t month) {
    const staff_approval *approval = contracts_approval_of(run->subject->book, month);
    rows *builder = run->builder;
    view_report_page_begin(run);
    rows_literal(builder, "Schedule ");
    words_put_month(builder, VIEW_REPORT_KEY_DAY, month);
    if (approval == NULL) {
        rows_literal(builder, ": not approved.");
        view_report_page_end(run);
        return;
    }
    rows_literal(builder, ": approved ");
    view_report_put_approved_on(run, month);
    rows_literal(builder, "by ");
    view_report_put_name(builder, run->subject, approval->person);
    if (approval->late != 0) rows_literal(builder, " (after the month started)");
    rows_literal(builder, unchanged_since(run->subject, approval) ? "; unchanged since." : "; changed since approval.");
    view_report_page_end(run);
}

static void put_people(view_report_run *run) {
    uint32_t person;
    if (run->person != 0) {
        if (view_report_contract_in(run->subject, run->person, &run->range) != NULL) {
            view_report_report_person(run, run->person);
        }
        view_report_report_findings(run, run->person, true);
        return;
    }
    person = view_report_next_declared(run->subject, 0, &run->range);
    while (person != 0) {
        view_report_report_person(run, person);
        view_report_report_findings(run, person, false);
        person = view_report_next_declared(run->subject, person, &run->range);
    }
}

static void put_schedules(view_report_run *run) {
    int32_t month = run->range.first_month;
    for (int round = 0; round < VIEW_REPORT_MONTHS_MAX && month != 0 && month <= run->range.last_month; round++) {
        put_schedule(run, month);
        month = eutime_month_next(month);
    }
}

void view_report_fill_report(rows *builder, const void *subject) {
    const view_report_subject *view_subject = subject;
    view_report_run run = {.subject = view_subject, .builder = builder, .person = view_subject->answered->person};
    if (!view_report_range_of(view_subject, &run.range)) return;
    put_head(&run);
    view_report_page_start(&run, view_subject->answered->offset);
    put_schedules(&run);
    run.n_findings = view_report_collect_findings(view_subject, &run.range);
    put_people(&run);
    view_report_report_undeclared(&run);
    view_report_page_finish(&run);
}
