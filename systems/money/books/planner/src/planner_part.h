#ifndef SYSTEMS_MONEY_BOOKS_PLANNER_SRC_PLANNER_PART_H
#define SYSTEMS_MONEY_BOOKS_PLANNER_SRC_PLANNER_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/planner/planner.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"

enum { PLANNER_BANK_NOTE_BYTES = 64, PLANNER_LOCAL_OFFSET_S = 7200 };

enum {
    PLANNER_DRAFTED_MOST = PLANNER_RECORDS_MAX,
    PLANNER_MATCH_MOST = 2 * PLANNER_EACH_MAX,
    PLANNER_LINKS_MOST = RULES_PLAN_MAX
};

typedef struct planner_why {
    uint8_t reason;
    uint8_t undocumented;
    uint8_t each;
    uint8_t reserved;
    int32_t night;
    uint32_t payee;
    core_str_t note;
} planner_why;

typedef struct planner_failure {
    uint8_t kind;
    uint8_t member;
    uint8_t reason;
    uint8_t reserved;
    uint32_t match;
} planner_failure;

typedef struct planner_scratch {
    recon_draft draft;
    recon_closed closed;
    rules_plan plan;
    rules_plan each;
    rules_item item;
    int64_t allocations[RULES_PLAN_MAX];
    const recon_member *listed[RECON_MATCH_MEMBERS_MAX];
    uint32_t words[PLANNER_STORED_MAX];
    uint32_t outcomes[PLANNER_KEPT_MAX];
    uint8_t notes[RULES_PLAN_MAX];
    uint8_t codes[RULES_PLAN_MAX];
    char text[BOOKS_ANSWERED_TEXT_MAX];
    char bank_note[PLANNER_BANK_NOTE_BYTES];
    uint32_t stored;
    uint32_t total;
    uint32_t rejected;
    uint32_t full;
} planner_scratch;

typedef struct planner_run {
    rules_inputs rules;
    recon_reads recon;
    const monthend_months *months;
    planner_scratch *scratch;
    ev_out *out;
    planner_why why;
    uint32_t person;
    uint32_t reserved;
    int64_t seconds;
} planner_run;

typedef struct planner_money {
    uint32_t lines;
    uint32_t cash;
    uint32_t first_line;
    uint32_t first_cash;
    uint32_t match;
} planner_money;

bool planner_call_holds(const call_request *call);
bool planner_run_open(planner_run *run, const ev_view *view, const ev_head *head, ev_out *out);
books_answered planner_answer_of(const call_request *call, uint8_t outcome);
void planner_answer(planner_run *run, const books_answered *answered, uint32_t tail_bytes);
void planner_broken(ev_out *out, const call_request *call);
void planner_refuse(planner_run *run, books_answered *answered, const planner_failure *failure);
planner_failure planner_failing(uint8_t kind, uint32_t member, uint8_t reason, uint32_t match);
bool planner_add_checked(int64_t left, int64_t right, int64_t *sum);
int64_t planner_magnitude(int64_t value);
uint32_t planner_members_used(const rules_plan *plan);

planner_failure planner_check(const planner_run *run, const rules_plan *plan);
int32_t planner_day_or_zero(int32_t day);
void planner_refuse_plan(planner_run *run, const rules_plan *plan, const planner_failure *failure,
                         books_answered *answered);
int32_t planner_match_month(const planner_run *run, const rules_plan *plan);
bool planner_sums_of(const planner_run *run, const rules_plan *plan, int64_t *money, int64_t *explained);
planner_failure planner_commit(planner_run *run, const rules_plan *plan);
void planner_notes_clear(planner_run *run);
void planner_link(planner_run *run, const rules_plan *plan, uint32_t match);
void planner_unlink(planner_run *run, const rules_plan *plan, uint32_t match);

money_invoices_link planner_link_of(const planner_run *run, uint32_t invoice);
uint8_t planner_link_problem(const planner_run *run, const invoices_set_payment *payment);
uint8_t planner_unlink_problem(const planner_run *run, const invoices_set_payment *payment);
uint8_t planner_paid_problem(const planner_run *run, const bank_payreq_payment_marked *marked);

void planner_put_word(char *text, uint32_t word);
uint32_t planner_failed_word(const planner_failure *failure);
uint32_t planner_made_word(const planner_run *run, uint32_t count, uint32_t match);
uint32_t planner_put_notes(const planner_run *run, uint32_t count);

void planner_on_apply(const ev_view *view, const ev_head *head, const books_apply_suggestions *event, ev_out *out);
void planner_on_match(const ev_view *view, const ev_head *head, const books_match *event, ev_out *out);
void planner_on_unmatch(const ev_view *view, const ev_head *head, const books_unmatch *event, ev_out *out);
void planner_on_void(const ev_view *view, const ev_head *head, const books_void *event, ev_out *out);

#endif
