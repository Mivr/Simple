#ifndef SYSTEMS_MONEY_BOOKS_VIEW_MATCH_SRC_VIEW_MATCH_GLUE_H
#define SYSTEMS_MONEY_BOOKS_VIEW_MATCH_SRC_VIEW_MATCH_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/view_match/view_match.h"

typedef struct {
    const bankbook_book *book;
    const recon_matches *matches;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_bank_bank *bank;
    const money_venue_venue *venue;
} view_match_sources;

typedef struct {
    const books_answered *answered;
    view_match_sources reads;
    rules_inputs rules;
    core_str_t text;
    view_match_scratch *scratch;
} view_match_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t silent;
    uint8_t reserved[6];
} view_match_plan;

typedef struct {
    const char *one;
    const char *many;
} view_match_noun;

typedef struct {
    uint8_t kind;
    uint8_t reject;
    uint8_t member_kind;
    uint8_t plan_reason;
    uint32_t member_ref;
    uint32_t match;
    uint32_t members;
    uint32_t held;
    int32_t day;
    int32_t match_day;
    int64_t money;
    int64_t explained;
    int64_t open;
} view_match_failure;

typedef struct {
    uint8_t reason;
    uint8_t undocumented;
    int32_t night;
    uint32_t payee;
} view_match_why;

typedef struct {
    uint8_t note;
    uint8_t code;
    uint8_t reserved[2];
    uint32_t match;
} view_match_noted;

const bankbook_book *view_match_read_book(const ev_view *view);
const recon_matches *view_match_read_matches(const ev_view *view);
const money_ledger_shared_ledger *view_match_read_ledger(const ev_view *view);
const money_invoices_slice *view_match_read_invoices(const ev_view *view);
const money_bank_bank *view_match_read_bank(const ev_view *view);
const money_venue_venue *view_match_read_venue(const ev_view *view);
unsigned char *view_match_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void view_match_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out);
view_match_plan view_match_plan_for(const view_match_subject *subject, uint32_t tail_bytes);
void view_match_fill_text(rows *builder, const void *subject);
void view_match_fill_broken(rows *builder, const void *subject);

int64_t view_match_sum(int64_t first, int64_t second);
int64_t view_match_sub(int64_t first, int64_t second);
int64_t view_match_magnitude(int64_t value);
int32_t view_match_clamped_day(int64_t day);
void view_match_put_date(rows *builder, int64_t day);
void view_match_put_month(rows *builder, int64_t day);
void view_match_put_amount(rows *builder, int64_t cents);
void view_match_put_code(rows *builder, uint16_t currency);
void view_match_put_money(rows *builder, int64_t cents, uint16_t currency);
void view_match_put_euro(rows *builder, int64_t cents);
void view_match_put_number(rows *builder, uint64_t value);
void view_match_put_count(rows *builder, uint64_t count, const view_match_noun *noun);
void view_match_put_label(rows *builder, const bankbook_book *book, uint32_t account);
void view_match_put_of_label(rows *builder, const bankbook_book *book, uint8_t account);
uint16_t view_match_currency_of(const bankbook_book *book, uint32_t account);

void view_match_put_money_line(rows *builder, const view_match_subject *subject, uint8_t kind, uint32_t ref);
void view_match_put_bank_line(rows *builder, const view_match_subject *subject, uint32_t line);
void view_match_put_signed_money(rows *builder, const view_match_subject *subject, uint8_t kind, uint32_t ref);
bool view_match_in_transit(const recon_matches *matches, uint32_t match);

void view_match_put_invoice_line(rows *builder, const view_match_subject *subject, uint32_t invoice);
void view_match_put_request_line(rows *builder, const view_match_subject *subject, uint32_t request);
void view_match_put_reason_line(rows *builder, const view_match_subject *subject, const recon_member *member);
void view_match_put_why(rows *builder, const view_match_subject *subject, const view_match_why *why);
void view_match_put_item(rows *builder, uint8_t kind, uint32_t ref);
void view_match_put_documents(rows *builder, const view_match_subject *subject, const recon_member *const *members,
                              size_t count);

void view_match_put_note(rows *builder, const rules_plan *plan, uint32_t member, const view_match_noted *noted);
void view_match_put_warning(rows *builder, const rules_plan *plan, uint32_t member, const view_match_noted *noted);
void view_match_put_removed(rows *builder, const rules_plan *plan, uint32_t member, const view_match_noted *noted);
void view_match_put_removal_warning(rows *builder, const rules_plan *plan, uint32_t member,
                                    const view_match_noted *noted);
uint32_t view_match_members_in(const rules_plan *plan);
void view_match_plan_of_members(rules_plan *plan, const recon_member *const *members, size_t count);

void view_match_put_failure(rows *builder, const view_match_failure *failure);
void view_match_put_refusal(rows *builder, const view_match_failure *failure);
void view_match_put_closed(rows *builder, int32_t day);
void view_match_failure_of(const view_match_subject *subject, view_match_failure *failure);
void view_match_put_recon_words(rows *builder, const view_match_failure *failure);
void view_match_put_over(rows *builder, const view_match_failure *failure);
void view_match_put_member(rows *builder, const view_match_failure *failure);
void view_match_put_span(rows *builder, const view_match_failure *failure);
void view_match_put_not_usable(rows *builder);

void view_match_fill_suggest(rows *builder, const void *subject);
void view_match_fill_apply(rows *builder, const void *subject);
void view_match_fill_apply_closed(rows *builder, const void *subject);
void view_match_fill_matched(rows *builder, const void *subject);
void view_match_fill_each(rows *builder, const void *subject);
void view_match_fill_match_refused(rows *builder, const void *subject);
void view_match_fill_dissolved(rows *builder, const void *subject);
void view_match_fill_unmatch_refused(rows *builder, const void *subject);
void view_match_fill_voided(rows *builder, const void *subject);
void view_match_fill_void_refused(rows *builder, const void *subject);

bool view_match_apply_pick(const view_match_subject *subject, uint32_t index, view_match_pick *pick);
void view_match_put_apply_failure(rows *builder, const view_match_subject *subject, const view_match_pick *pick);
void view_match_put_plan_items(rows *builder, const view_match_subject *subject, const view_match_pick *pick);
void view_match_put_match_items(rows *builder, const view_match_subject *subject, uint32_t match);
void view_match_put_rule(rows *builder, const view_match_subject *subject, const rules_item *item,
                         const rules_candidate *candidate);
size_t view_match_members_of(const view_match_subject *subject, uint32_t match, const recon_member **members);
bool view_match_valid_reads(const view_match_subject *subject);

#endif
