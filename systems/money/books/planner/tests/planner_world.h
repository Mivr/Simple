#ifndef SYSTEMS_MONEY_BOOKS_PLANNER_TESTS_PLANNER_WORLD_H
#define SYSTEMS_MONEY_BOOKS_PLANNER_TESTS_PLANNER_WORLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/planner/planner.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"

enum {
    SCENE_EUR = 978,
    SCENE_BGN = 975,
    SCENE_PERSON = 7,
    SCENE_SYSTEM = 2,
    SCENE_SLOT = 5,
    SCENE_TOOL = 9,
    SCENE_NO_KIND = 0xFFFF,
    SCENE_KIND_CARD_SETTLEMENT = 1,
    SCENE_KIND_FEE = 2,
    SCENE_KIND_TRANSFER_IN = 3,
    SCENE_KIND_TRANSFER_OUT = 4,
    SCENE_KIND_OWN_TRANSFER = 5,
    SCENE_KIND_PAYOUT = 6,
    SCENE_KIND_CASH_DEPOSIT = 7,
    SCENE_KIND_CASH_WITHDRAWAL = 8
};

static const int64_t SCENE_TIME_US = 1796400000000000;

typedef struct scene_why {
    uint8_t reason;
    uint8_t undocumented;
    uint8_t each;
    uint8_t reason_cents_given;
    int32_t night;
    uint32_t payee;
    int64_t reason_cents;
    const char *note;
} scene_why;

bool scene_open(void);
void scene_reset(void);
evplan_rc scene_built(evwire_report *found);
const evplan *scene_plan(void);
bankbook_book *scene_book(void);
recon_matches *scene_matches(void);
monthend_months *scene_months(void);
money_ledger_shared_ledger *scene_ledger(void);
money_invoices_slice *scene_invoices(void);
money_bank_bank *scene_bank(void);
int32_t scene_day(const char *text);

uint8_t scene_account(const char *label, uint8_t kind, uint16_t currency);
uint32_t scene_line(uint8_t account, const char *day, int64_t cents, uint8_t kind);
bool scene_line_texts(uint32_t line, const char *name, const char *reference, const char *party);
bool scene_card_night(uint32_t line, const char *night, uint16_t rows);
uint32_t scene_cash(const char *night, int32_t signed_cents, uint8_t kind, uint8_t category);
uint32_t scene_invoice(int32_t gross_cents, uint8_t kind, const char *number, const char *iban);
bool scene_link(uint32_t invoice, uint8_t paid_by, uint32_t reference);
uint32_t scene_request(int32_t cents, const char *iban, const char *requested_day);
bool scene_request_status(uint32_t request, uint8_t status);

bool planner_scene_fold(uint16_t kind, const void *payload, uint32_t bytes);
bool scene_close_month(const char *month_first);
bool scene_void(uint8_t what, uint32_t target, uint8_t reason);
bool scene_void_cash(uint32_t entry);
uint32_t scene_settle(uint32_t line, uint8_t reason);
bool scene_hold(uint32_t line, uint32_t matches, uint32_t reasons);
bool scene_old_month(void);
bool scene_match_world(void);

void direct_time(int64_t time_us);
void direct_drop_reads(bool dropped);
void direct_person(uint32_t person);
bool direct_handle(uint16_t kind, const void *payload, uint32_t bytes);
uint32_t direct_count(uint16_t kind);
uint32_t direct_total(void);
bool direct_find(uint16_t kind, uint32_t nth, void *out, size_t bytes);
bool direct_sound(void);
const books_answered *direct_answer(void);
core_str_t direct_answer_text(void);
bool planner_direct_fold_outputs(void);

call_request direct_call(void);
const books_answered *direct_apply(const char *month_first, uint8_t account);
const books_answered *direct_match(const books_match_member *members, uint32_t count, const scene_why *why);
const books_answered *direct_unmatch(uint32_t match, const char *why);
const books_answered *direct_void(uint8_t what, uint32_t target, uint8_t reason);

books_match_member scene_member(uint8_t kind, uint32_t ref);
books_match_member scene_given(uint8_t kind, uint32_t ref, int64_t cents);
scene_why scene_reason(uint8_t reason);
uint8_t direct_note_of(uint32_t member);
uint8_t direct_code_of(uint32_t member);
planner_outcome direct_applied(uint32_t index, uint32_t *item_word);

#endif
