#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/recon/recon.h"
#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_kit.h"
#include "tools/convert/books/tests/books_new_digest.h"

enum { MEMBERS_CAP = 4, DEVICE = 1, KIND = 1, CURRENCY = 978, SOURCE = 1 };

static bankbook_state book;
static recon_state recon;
static monthend_state months;
static fiscal_state fiscal;

static void fold_into(const ev_module *module, void *state, const kit_record *record) {
    for (uint16_t index = 0; index < module->selector_count; index++) {
        const ev_selector *selector = &module->selectors[index];
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind != record->head.kind) continue;
            selector->folds[fold].fold((unsigned char *)state + selector->offset, &record->head, record->copy);
        }
    }
}

static void digest_lines(digest_state *state, uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        const books_bankbook_line_set *line = bankbook_line_of(&book.book, number);
        digest_line view = {0, 0, 0, 0, 0};
        if (line != NULL) {
            view.amount = line->amount_cents;
            view.balance = line->balance_cents;
            view.name_bytes = (uint32_t)bankbook_text(&book.book, number, BOOKS_TEXT_NAME).len;
            view.reference_bytes = (uint32_t)bankbook_text(&book.book, number, BOOKS_TEXT_REFERENCE).len;
            view.party_bytes = (uint32_t)bankbook_text(&book.book, number, BOOKS_TEXT_PARTY_ACCOUNT).len;
        }
        digest_line_add(state, &view);
    }
}

static void digest_matches(digest_state *state, uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        const recon_match *match = recon_match_of(&recon.matches, number);
        const recon_member *members[MEMBERS_CAP];
        digest_match view = {0, 0, 0, 0, 0, 0};
        if (match != NULL) {
            view.members = match->n_members;
            view.flags = match->flags;
            view.sum = match->sum_cents;
            if (recon_members_of(&recon.matches, number, members, MEMBERS_CAP) > 0) view.first_amount = members[0]->amount_cents;
            view.note_bytes = (uint32_t)recon_text(&recon.matches, number, BOOKS_RECON_TEXT_NOTE).len;
            view.reason_bytes = (uint32_t)recon_text(&recon.matches, number, BOOKS_RECON_TEXT_DISSOLVE).len;
        }
        digest_match_add(state, &view);
    }
}

static void digest_months(digest_state *state, const fuzz_model *model) {
    for (uint32_t index = 0; index < model->n_closed; index++) {
        const monthend_month_row *month = monthend_month_of(&months.months, model->closed_days[index]);
        digest_month view;
        memset(&view, 0, sizeof view);
        if (month != NULL) {
            memcpy(view.figures, &month->figures, sizeof view.figures);
            view.closes = month->closes;
            view.state = month->state;
        }
        digest_month_add(state, &view);
    }
}

static void digest_reports(digest_state *state, const fuzz_model *model) {
    for (uint32_t index = 0; index < model->n_reports; index++) {
        fiscal_key key = {model->report_days[index], CURRENCY, DEVICE, KIND, SOURCE, {0, 0, 0}};
        const books_fiscal_report_set *report = fiscal_report(&fiscal.book, &key);
        digest_report view;
        memset(&view, 0, sizeof view);
        if (report != NULL) {
            memcpy(view.amounts, report->amounts, sizeof view.amounts);
            view.present = 1;
        }
        digest_report_add(state, &view);
    }
}

uint64_t new_books_digest(int count, const fuzz_model *model, digest_seen *seen) {
    digest_state state;
    memset(&book, 0, sizeof book);
    memset(&recon, 0, sizeof recon);
    memset(&months, 0, sizeof months);
    memset(&fiscal, 0, sizeof fiscal);
    for (int index = 0; index < count; index++) {
        fold_into(&bankbook_module, &book, &convert_books_kit_records[index]);
        fold_into(&recon_module, &recon, &convert_books_kit_records[index]);
        fold_into(&monthend_module, &months, &convert_books_kit_records[index]);
        fold_into(&fiscal_module, &fiscal, &convert_books_kit_records[index]);
    }
    digest_begin(&state);
    digest_lines(&state, model->next_line);
    digest_matches(&state, model->next_match);
    digest_months(&state, model);
    digest_reports(&state, model);
    digest_sum(seen, &state.seen);
    return state.value;
}
