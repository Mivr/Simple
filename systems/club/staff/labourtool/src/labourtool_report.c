#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_report.h"

static const char *const report_names[] = {"month", "to_month", "person", "offset"};

static bool months_ok(int32_t first_month, int32_t last_month, core_buf_t *text) {
    int32_t month = first_month;
    int counted = 1;
    if (last_month < first_month) return labourtool_fail(text, "to_month: must not be before month.");
    while (month < last_month && counted <= LABOURTOOL_REPORT_MONTHS_MAX) {
        month = eutime_month_next(month);
        counted++;
    }
    if (counted > LABOURTOOL_REPORT_MONTHS_MAX) {
        return labourtool_fail(text, "to_month: give at most four months from month.");
    }
    return true;
}

static bool report_args(labourtool_report_t *report, const json_value_t *args, core_buf_t *text, size_t *offset) {
    labourtool_range_t *range = &report->range;
    labourtool_arg_t given;
    if (!labourtool_args_known(args, report_names, sizeof report_names / sizeof report_names[0], text)) return false;
    range->first_month = eutime_month_first(report->run->today);
    if (labourtool_arg_month(args, "month", &range->first_month, text) == LABOURTOOL_ARG_BAD) return false;
    range->last_month = range->first_month;
    given = labourtool_arg_month(args, "to_month", &range->last_month, text);
    if (given == LABOURTOOL_ARG_BAD) return false;
    if (labourtool_arg_person(report->run, args, &report->person, text) == LABOURTOOL_ARG_BAD) return false;
    if (!labourtool_arg_offset(args, offset, text)) return false;
    if (!months_ok(range->first_month, range->last_month, text)) return false;
    range->from_day = range->first_month;
    range->to_day = eutime_month_next(range->last_month) - 1;
    return true;
}

static uint32_t declared_people(const labourtool_report_t *report) {
    uint32_t person = labourtool_next_declared(report->run, 0, &report->range), count = 0;
    while (person != 0) {
        count++;
        person = labourtool_next_declared(report->run, person, &report->range);
    }
    return count;
}

static void put_head(core_buf_t *text, const labourtool_report_t *report) {
    const contracts_contract_t *contract;
    labourtool_put(text, "Labour report ");
    labourtool_put_range(text, &report->range);
    if (report->person == 0) {
        labourtool_put(text, ": ");
        labourtool_put_count(text, declared_people(report), "declared person.", "declared people.");
        core_buf_put_char(text, '\n');
        return;
    }
    labourtool_put(text, ", ");
    labourtool_put_person(text, report->run, report->person);
    contract = labourtool_contract_in(report->run, report->person, &report->range);
    if (contract == NULL) {
        labourtool_put(text, ": not declared in ");
        labourtool_put_range(text, &report->range);
        labourtool_put_line(text, ".");
        return;
    }
    labourtool_put(text, ": ");
    labourtool_put(text, labourtool_kind_word(contract->kind));
    core_buf_put_char(text, ' ');
    labourtool_put_terms(text, contract);
    labourtool_put_line(text, ".");
}

static bool unchanged_since(const labourtool_run_t *run, const contracts_approval_t *approval) {
    contracts_fingerprint_t *now = &run->ctx->fingerprint;
    if (!contracts_fingerprint(run->contracts, run->shifts, run->cal, approval->month_day, now)) return false;
    return now->shifts == approval->shifts && now->hash == approval->hash;
}

static void put_schedule(labourtool_report_t *report, int32_t month) {
    const labourtool_run_t *run = report->run;
    const contracts_approval_t *approval = contracts_approval(run->contracts, month);
    core_buf_t *text = report->page.text;
    labourtool_page_begin(&report->page);
    labourtool_put(text, "Schedule ");
    labourtool_put_month(text, month);
    if (approval == NULL) {
        labourtool_put(text, ": not approved.");
        labourtool_page_end(&report->page);
        return;
    }
    labourtool_put(text, ": approved ");
    labourtool_put_date(text, eutime_local_day(approval->decided_utc, CLUB_UTC_OFFSET_S));
    labourtool_put(text, " by ");
    labourtool_put_name(text, run, approval->person);
    if (approval->late != 0) labourtool_put(text, " (after the month started)");
    labourtool_put(text, unchanged_since(run, approval) ? "; unchanged since." : "; changed since approval.");
    labourtool_page_end(&report->page);
}

static void put_people(labourtool_report_t *report) {
    uint32_t person;
    if (report->person != 0) {
        if (labourtool_contract_in(report->run, report->person, &report->range) != NULL) {
            labourtool_report_person(report, report->person);
        }
        labourtool_report_findings(report, report->person, true);
        return;
    }
    person = labourtool_next_declared(report->run, 0, &report->range);
    while (person != 0) {
        labourtool_report_person(report, person);
        labourtool_report_findings(report, person, false);
        person = labourtool_next_declared(report->run, person, &report->range);
    }
}

bool labourtool_report(labourtool_run_t *run, const json_value_t *args, core_buf_t *text) {
    labourtool_report_t report;
    size_t offset = 0;
    int32_t month;
    report.run = run;
    report.person = 0;
    report.n_findings = 0;
    if (!report_args(&report, args, text, &offset)) return false;
    put_head(text, &report);
    labourtool_page_start(&report.page, text, offset);
    for (month = report.range.first_month; month != 0 && month <= report.range.last_month;
         month = eutime_month_next(month)) {
        put_schedule(&report, month);
    }
    report.n_findings = labourtool_collect_findings(run, report.range.from_day, report.range.to_day);
    put_people(&report);
    labourtool_report_undeclared(&report);
    labourtool_page_finish(&report.page, " more");
    return true;
}
