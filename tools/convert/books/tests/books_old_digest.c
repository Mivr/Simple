#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/books/monthend/monthend.h"
#include "systems/club/books/recon/recon.h"
#include "tools/convert/books/old/old_books.h"
#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_old_digest.h"

enum { LOG_HEADER = 32, RECORD_BYTES = 104, PAYLOAD_AT = 24, DEVICE = 1, KIND = 1, CURRENCY = 978, SOURCE = 1, MEMBERS_CAP = 4 };

static bankbook_slice_t book;
static recon_slice_t recon;
static monthend_slice_t months;
static fiscal_slice_t fiscal;

typedef struct family {
    const ev_type_t *rows;
    const size_t *count;
} family;

static void fold_all(const ev_t *event) {
    bankbook_fold(&book, event);
    recon_fold(&recon, event);
    monthend_fold(&months, event);
    fiscal_fold(&fiscal, event);
}

static void put(const ev_type_t *row, const unsigned char *record) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (ev_put(&event, row, record + PAYLOAD_AT, row->payload)) fold_all(&event);
}

static void apply(const unsigned char *record) {
    uint16_t type = (uint16_t)(record[0] | (record[1] << 8));
    const family kinds[] = {
        {bankbook_types, &bankbook_n_types}, {recon_types, &recon_n_types},
        {fiscal_types, &fiscal_n_types}, {monthend_types, &monthend_n_types},
    };
    if (type < 0x1040 || type > 0x1074) return;
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        for (size_t row = 0; row < *kinds[index].count; row++) {
            if (kinds[index].rows[row].id == type) put(&kinds[index].rows[row], record);
        }
    }
}

static void digest_lines(digest_state *state, uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        const bankbook_line_t *line = bankbook_line(&book, number);
        digest_line line_view = {0, 0, 0, 0, 0};
        if (line != NULL) {
            line_view.amount = line->amount_cents;
            line_view.balance = line->balance_cents;
            line_view.name_bytes = (uint32_t)bankbook_text(&book, number, BANKBOOK_TEXT_NAME).len;
            line_view.reference_bytes = (uint32_t)bankbook_text(&book, number, BANKBOOK_TEXT_REFERENCE).len;
            line_view.party_bytes = (uint32_t)bankbook_text(&book, number, BANKBOOK_TEXT_PARTY_ACCOUNT).len;
        }
        digest_line_add(state, &line_view);
    }
}

static void digest_matches(digest_state *state, uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        const recon_match_t *match = recon_match(&recon, number);
        const recon_member_rec_t *members[MEMBERS_CAP];
        digest_match view = {0, 0, 0, 0, 0, 0};
        if (match != NULL) {
            view.members = match->n_members;
            view.flags = match->flags;
            view.sum = match->sum_cents;
            if (recon_members(&recon, number, members, MEMBERS_CAP) > 0) view.first_amount = members[0]->amount_cents;
            view.note_bytes = (uint32_t)recon_text(&recon, number, OLD_RECON_TEXT_NOTE).len;
            view.reason_bytes = (uint32_t)recon_text(&recon, number, OLD_RECON_TEXT_DISSOLVE).len;
        }
        digest_match_add(state, &view);
    }
}

static void digest_months(digest_state *state, const fuzz_model *model) {
    for (uint32_t index = 0; index < model->n_closed; index++) {
        const monthend_month_t *month = monthend_month(&months, model->closed_days[index]);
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
        const fiscal_report_t *report = fiscal_report(&fiscal, DEVICE, KIND, model->report_days[index], CURRENCY, SOURCE);
        digest_report view;
        memset(&view, 0, sizeof view);
        if (report != NULL) {
            memcpy(view.amounts, report->amounts, sizeof view.amounts);
            view.present = 1;
        }
        digest_report_add(state, &view);
    }
}

uint64_t old_books_digest(const unsigned char *log, uint64_t size, const fuzz_model *model, digest_seen *seen) {
    digest_state state;
    memset(&book, 0, sizeof book);
    memset(&recon, 0, sizeof recon);
    memset(&months, 0, sizeof months);
    memset(&fiscal, 0, sizeof fiscal);
    for (uint64_t place = LOG_HEADER; place + RECORD_BYTES <= size; place += RECORD_BYTES) apply(log + place);
    digest_begin(&state);
    digest_lines(&state, model->next_line);
    digest_matches(&state, model->next_match);
    digest_months(&state, model);
    digest_reports(&state, model);
    digest_sum(seen, &state.seen);
    return state.value;
}
