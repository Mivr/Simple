#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_requests/src/view_requests_glue.h"

static const view_requests_noun view_requests_nouns[] = {
    {"payment request", "payment requests"},
    {"open payment request", "open payment requests"},
    {"paid payment request", "paid payment requests"},
    {"cancelled payment request", "cancelled payment requests"},
};

static void view_requests_put_header(rows *builder, uint8_t status, size_t matched) {
    const view_requests_noun *noun = &view_requests_nouns[status];
    rows_begin(builder, BANK_LINES_SHAPE_HEAD);
    if (matched == 0u) {
        rows_literal(builder, "No ");
        rows_literal(builder, noun->many);
    } else {
        view_requests_put_number(builder, matched);
        rows_literal(builder, " ");
        rows_literal(builder, matched == 1u ? noun->one : noun->many);
    }
    rows_literal(builder, ".\n");
}

typedef struct view_requests_listing {
    money_bank_request_page query;
    size_t got;
    uint32_t limit;
    uint32_t reserved;
} view_requests_listing;

static size_t view_requests_put_page(rows *builder, const view_requests_subject *subject, const view_requests_listing *listing) {
    for (size_t position = 0; position < listing->got; position++) {
        rows mark = *builder;
        view_requests_put_request_line(builder, subject, subject->scratch->page[position]);
        if (rows_shown(builder) <= listing->limit) continue;
        rows_restore(builder, &mark);
        return position;
    }
    return listing->got;
}

void view_requests_fill_list(rows *builder, const void *subject) {
    const view_requests_subject *held = subject;
    view_requests_listing listing = {.limit = bank_lines_limit(rows_shown(builder))};
    size_t shown;
    listing.query = (money_bank_request_page){.status = held->answered->status, .skip = held->answered->offset,
                                              .out = held->scratch->page, .cap = VIEW_REQUESTS_PAGE, .matched = 0};
    listing.got = money_bank_requests_list(held->bank, &listing.query);
    view_requests_put_header(builder, held->answered->status, listing.query.matched);
    shown = view_requests_put_page(builder, held, &listing);
    if ((size_t)held->answered->offset + shown >= listing.query.matched) return;
    rows_begin(builder, BANK_LINES_SHAPE_LINE);
    bank_lines_put_not_shown(builder, listing.query.matched - held->answered->offset - shown,
                             (uint64_t)held->answered->offset + shown);
}

void view_requests_fill_one(rows *builder, const void *subject) {
    const view_requests_subject *held = subject;
    uint32_t request = held->answered->request;
    const money_bank_request *record = money_bank_request_of(held->bank, request);
    rows_begin(builder, BANK_LINES_SHAPE_HEAD);
    rows_literal(builder, "Request ");
    view_requests_put_number(builder, request);
    rows_literal(builder, ": ");
    view_requests_put_state(builder, held, record);
    rows_literal(builder, ".\n");
    view_requests_put_request_line(builder, held, record);
    if (record->status != MONEY_BANK_REQUESTED) return;
    view_requests_pay pay = {.iban = view_requests_iban_of(record), .reason = view_requests_reason_of(held, request),
                             .cents = record->amount_cents};
    rows_begin(builder, BANK_LINES_SHAPE_LINE);
    rows_literal(builder, "Pay it in the Viva app:\n");
    view_requests_put_pay_block(builder, held, &pay);
}
