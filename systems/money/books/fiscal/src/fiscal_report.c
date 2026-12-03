#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/src/fiscal_glue.h"

static books_fiscal_report_set report_of(const books_monthend_submit_fiscal_report *event) {
    books_fiscal_report_set report;
    memset(&report, 0, sizeof report);
    report.device = event->device;
    report.kind = event->kind;
    report.currency = event->currency;
    report.month_day = event->month_day;
    report.file = event->file;
    report.first_z = event->first_z;
    report.last_z = event->last_z;
    report.flags = event->flags;
    report.review = event->review;
    report.source = event->source;
    report.z_count = event->z_count;
    memcpy(report.amounts, event->amounts, sizeof report.amounts);
    memcpy(report.rates, event->rates, sizeof report.rates);
    return report;
}

static uint8_t device_field_problem(const books_fiscal_report_set *report, const books_fiscal_device_set *device) {
    if (device != NULL && report->source == BOOKS_REPORT_ZSUM && device->mirror == BOOKS_MIRROR_POS) {
        return BOOKS_FISCAL_REJECT_BAD_FIELD;
    }
    return device == NULL ? BOOKS_FISCAL_REJECT_UNKNOWN : FISCAL_VALID;
}

static uint8_t report_problem(const fiscal_book *book, const books_monthend_submit_fiscal_report *event,
                              const books_fiscal_report_set *report) {
    uint8_t problem = fiscal_report_field_problem(report);
    if (!fiscal_all_zero(event->reserved, sizeof event->reserved)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (problem == FISCAL_VALID) problem = device_field_problem(report, fiscal_device(book, report->device));
    if (problem == FISCAL_VALID) problem = fiscal_report_range_problem(report);
    if (problem != FISCAL_VALID) return problem;
    if (!fiscal_active(book, report->device, report->month_day)) return BOOKS_FISCAL_REJECT_NOT_ACTIVE;
    if (fiscal_month_closed(book, report->month_day)) return BOOKS_FISCAL_REJECT_CLOSED;
    return FISCAL_VALID;
}

static bool person_decided(const books_fiscal_report_set *held, const books_fiscal_report_set *report) {
    return (held->flags & BOOKS_REPORT_CHECKED) != 0 && (report->flags & BOOKS_REPORT_CHECKED) == 0;
}

static uint8_t held_problem(const fiscal_book *book, const books_fiscal_report_set *held,
                            const books_fiscal_report_set *report) {
    if (held != NULL && person_decided(held, report)) return BOOKS_FISCAL_REJECT_PERSON_DECIDED;
    if (held == NULL && fiscal_reports_used(book) >= FISCAL_REPORTS_CAP) return BOOKS_FISCAL_REJECT_FULL;
    return FISCAL_VALID;
}

static const books_fiscal_report_set *held_report(const fiscal_book *book, const books_fiscal_report_set *report) {
    fiscal_key key = {.month_day = report->month_day, .currency = report->currency, .device = report->device,
                      .kind = report->kind, .source = report->source};
    return fiscal_report(book, &key);
}

static void submit(ev_out *out, const fiscal_book *book, const books_monthend_submit_fiscal_report *event,
                   const fiscal_asked *asked) {
    books_fiscal_report_set report = report_of(event);
    const books_fiscal_report_set *held;
    uint8_t problem = report_problem(book, event, &report);
    if (problem == FISCAL_VALID) {
        held = held_report(book, &report);
        if (held != NULL && memcmp(held, &report, sizeof report) == 0) {
            (void)fiscal_answer(out, asked, BOOKS_OUTCOME_UNCHANGED, 0);
            return;
        }
        problem = held_problem(book, held, &report);
    }
    if (problem != FISCAL_VALID) {
        (void)fiscal_refuse(out, asked, BOOKS_REQUEST_MONTHEND_SUBMIT_FISCAL_REPORT, problem);
        return;
    }
    if (!fiscal_emit_report_set(out, &report)) return;
    (void)fiscal_answer(out, asked, BOOKS_OUTCOME_DONE, 0);
}

void fiscal_on_submit_report(const ev_view *view, const ev_head *head,
                             const books_monthend_submit_fiscal_report *event, ev_out *out) {
    const fiscal_book *book = fiscal_read_book(view);
    fiscal_asked asked = {.call = &event->call, .month_day = event->month_day, .device = event->device,
                          .kind = event->kind, .source = event->source};
    (void)head;
    if (!fiscal_call_holds(&event->call)) return;
    if (book == NULL) {
        (void)fiscal_answer(out, &asked, BOOKS_OUTCOME_BROKEN, 0);
        return;
    }
    submit(out, book, event, &asked);
}

static bool report_fact_ok(const fiscal_book *book, const books_fiscal_report_set *report) {
    if (fiscal_report_field_problem(report) != FISCAL_VALID) return false;
    if (fiscal_report_range_problem(report) != FISCAL_VALID) return false;
    return fiscal_device(book, report->device) != NULL;
}

static void insert_report(fiscal_book *book, uint32_t position, const books_fiscal_report_set *report) {
    uint32_t used = fiscal_reports_used(book);
    books_fiscal_report_set *row = &book->reports[position];
    memmove(row + 1, row, (size_t)(used - position) * sizeof *row);
    *row = *report;
    book->n_reports = used + 1u;
}

void fiscal_book_on_report_set(fiscal_book *book, const ev_head *head, const books_fiscal_report_set *event) {
    uint32_t used = fiscal_reports_used(book);
    uint32_t position;
    (void)head;
    if (!report_fact_ok(book, event)) {
        fiscal_count_rejected(book);
        return;
    }
    position = fiscal_report_at(book, event);
    if (position < used && fiscal_same_key(&book->reports[position], event)) {
        book->reports[position] = *event;
        return;
    }
    if (used >= FISCAL_REPORTS_CAP) {
        fiscal_count_rejected(book);
        return;
    }
    insert_report(book, position, event);
}
