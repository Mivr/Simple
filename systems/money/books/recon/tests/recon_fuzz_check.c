#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/books/recon/tests/recon_fuzz_check.h"

enum { DATE_TEXT = 16, CLOSE_FIRST = 1, POOL_PRESET = 8 };

void recon_fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool date_text(fuzz_date date, char *text) {
    int written = snprintf(text, DATE_TEXT, "%04u-%02u-%02u", (unsigned)date.year, (unsigned)date.month,
                           (unsigned)date.day);
    return written > 0 && written < DATE_TEXT;
}

static bool build_lines(void) {
    char text[DATE_TEXT];
    for (uint32_t index = 0; index < FUZZ_LINES; index++) {
        const fuzz_line *line = &fuzz_lines[index];
        if (!date_text(line->date, text) || world_line(line->account, text, line->amount_cents) != index + 1u) {
            return false;
        }
        if (line->voided != 0 && !world_void_line(index + 1u)) return false;
    }
    return true;
}

static bool build_entries(void) {
    char text[DATE_TEXT];
    for (uint32_t index = 0; index < FUZZ_ENTRIES; index++) {
        const fuzz_entry *entry = &fuzz_entries[index];
        uint32_t made;
        if (!date_text(entry->date, text)) return false;
        made = entry->correction != 0 ? world_correction(text, entry->direction, entry->amount_cents)
                                      : world_cash(text, entry->direction, entry->amount_cents);
        if (made != index + 1u) return false;
        if (entry->voided != 0) world_void_cash(made);
    }
    return true;
}

static bool build_documents(void) {
    for (uint32_t index = 0; index < FUZZ_INVOICES; index++) {
        const fuzz_invoice *invoice = &fuzz_invoices[index];
        if (world_invoice(invoice->kind, invoice->gross_cents, invoice->currency) != index + 1u) return false;
        if (invoice->read != 0) continue;
        recon_world_invoices()->records[index].verdict = MONEY_INVOICES_VERDICT_NONE;
        recon_world_invoices()->records[index].reader_state = INVOICES_NEW;
    }
    for (uint32_t index = 0; index < FUZZ_REQUESTS; index++) {
        const fuzz_request *request = &fuzz_requests[index];
        if (recon_world_request(request->amount_cents, request->status) != index + 1u) return false;
        if (request->linked != 0) world_link(1, index + 1u);
    }
    return true;
}

static bool fixture_agrees(void) {
    for (uint32_t index = 0; index < FUZZ_LINES; index++) {
        recon_line facts = world_line_facts(index + 1u);
        if (facts.has_euro != fuzz_lines[index].has_euro || facts.booked_day != fuzz_days(fuzz_lines[index].date)) {
            return false;
        }
        if (facts.has_euro != 0 && facts.euro_cents != fuzz_lines[index].euro_cents) return false;
    }
    for (uint32_t index = 0; index < FUZZ_INVOICES; index++) {
        if (money_invoices_gross_cents(recon_world_invoices(), index + 1u) != fuzz_invoices[index].signed_gross) return false;
    }
    return true;
}

static void close_months(uint8_t flags, model_view *view) {
    view->closed_count = 0;
    for (uint32_t index = 0; index < FUZZ_CLOSED_MAX; index++) {
        int32_t month = fuzz_days(fuzz_closable[index]);
        if ((flags & (CLOSE_FIRST << index)) == 0) continue;
        recon_fuzz_require(recon_closed_add(world_closed(), month));
        view->closed[view->closed_count++] = month;
    }
}

bool fuzz_build_world(uint8_t flags, model_view *view) {
    static bool verified;
    world_setup();
    if (!build_lines() || !build_entries() || !build_documents()) return false;
    if (!verified && !fixture_agrees()) return false;
    verified = true;
    close_months(flags, view);
    if ((flags & POOL_PRESET) != 0) world_book()->pool_used = RECON_POOL_BYTES - FUZZ_POOL_LEFT;
    return true;
}

static void compare_text(const model_match *expected, uint32_t match, uint8_t field) {
    core_str_t text = recon_text(world_book(), match, field);
    uint8_t state = expected->text_state[field - 1u];
    recon_fuzz_require(recon_text_missing(world_book(), match, field) == (state == MODEL_TEXT_MISSING));
    if (state != MODEL_TEXT_STORED) {
        recon_fuzz_require(text.len == 0);
        return;
    }
    recon_fuzz_require(text.len == expected->text_length[field - 1u]);
    recon_fuzz_require(memcmp(text.ptr, expected->text[field - 1u], text.len) == 0);
}

static void compare_match(const model_book *model, uint32_t match) {
    const model_match *expected = model_match_of(model, match);
    const recon_match *actual = recon_match_of(world_book(), match);
    recon_fuzz_require(actual != NULL && expected != NULL);
    recon_fuzz_require(actual->sum_cents == expected->sum && actual->n_members == expected->members);
    recon_fuzz_require(actual->month_day == expected->month && actual->opened_by == expected->person);
    recon_fuzz_require(((actual->flags & RECON_MATCH_DISSOLVED) != 0) == expected->dissolved);
    recon_fuzz_require(((actual->flags & RECON_MATCH_BALANCED) != 0) == (expected->sum == 0));
    recon_fuzz_require(actual->dissolved_by == expected->dissolved_by);
    recon_fuzz_require(recon_month_unbalanced(world_book(), expected->month) ==
                 model_month_unbalanced(model, expected->month));
    compare_text(expected, match, BOOKS_RECON_TEXT_NOTE);
    compare_text(expected, match, BOOKS_RECON_TEXT_DISSOLVE);
}

static void compare_member(const model_member *expected, const recon_member *actual) {
    recon_fuzz_require(actual->match == expected->match && actual->ref == expected->ref);
    recon_fuzz_require(actual->night == expected->night && actual->payee == expected->payee);
    recon_fuzz_require(actual->decided_by == expected->person && actual->amount_cents == expected->amount);
    recon_fuzz_require(actual->kind == expected->kind && actual->reason == expected->reason);
    recon_fuzz_require(actual->undocumented == expected->undocumented);
}

static void compare_subject(const model_book *model, uint8_t kind, uint32_t ref) {
    recon_fuzz_require(recon_allocated_of(world_book(), kind, ref) == model_allocated(model, kind, ref));
    recon_fuzz_require(recon_unbalanced_of(world_book(), kind, ref) == model_unbalanced(model, kind, ref));
}

static void compare_money(const model_book *model) {
    for (uint32_t line = 1; line <= FUZZ_LINES; line++) {
        const fuzz_line *fixture = &fuzz_lines[line - 1u];
        recon_line facts = world_line_facts(line);
        bool matched = model_allocated(model, BOOKS_MEMBER_LINE, line) == fixture->euro_cents &&
                       model_unbalanced(model, BOOKS_MEMBER_LINE, line) == 0;
        if (fixture->has_euro == 0) matched = false;
        if (fixture->voided != 0) matched = true;
        recon_fuzz_require(recon_line_matched(world_book(), &facts) == matched);
    }
    for (uint32_t entry = 1; entry <= FUZZ_ENTRIES; entry++) {
        const fuzz_entry *fixture = &fuzz_entries[entry - 1u];
        int64_t signed_amount = fixture->direction == LEDGER_SHARED_OUT ? -(int64_t)fixture->amount_cents
                                                                        : fixture->amount_cents;
        bool matched = fixture->voided != 0 || (model_allocated(model, BOOKS_MEMBER_CASH, entry) == signed_amount &&
                                                model_unbalanced(model, BOOKS_MEMBER_CASH, entry) == 0);
        recon_fuzz_require(recon_cash_matched(world_book(), world_reads()->ledger, entry) == matched);
    }
}

void fuzz_compare(const model_book *model) {
    const recon_matches *book = world_book();
    recon_fuzz_require(book->n_matches == model->n_matches && book->n_members == model->n_members);
    recon_fuzz_require(book->n_rejected == model->n_rejected && book->n_refused == model->n_refused);
    recon_fuzz_require(book->pool_used == model->pool_used);
    for (uint32_t match = 1; match <= model->n_matches; match++) compare_match(model, match);
    for (uint32_t index = 0; index < model->n_members; index++) {
        compare_member(&model->members[index], &book->members[index]);
    }
    for (uint32_t index = 0; index < model->n_subjects; index++) {
        compare_subject(model, model->subjects[index].kind, model->subjects[index].ref);
    }
    for (uint8_t kind = BOOKS_MEMBER_LINE; kind <= BOOKS_MEMBER_REQUEST; kind++) {
        for (uint32_t ref = 1; ref <= FUZZ_LINES; ref++) compare_subject(model, kind, ref);
    }
    compare_money(model);
    recon_fuzz_require(world_transit_agrees());
}
