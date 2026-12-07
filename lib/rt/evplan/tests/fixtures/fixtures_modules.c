#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/tests/fixtures/fixtures.h"

static const ev_emit counter_add_emits[] = {
    {.kind = COUNTS_ADDED, .most = 1, .entry = &evplan_counts_added_entry},
    {.kind = COUNTS_REFUSED, .most = 1, .entry = &evplan_counts_refused_entry},
};

static const ev_handler counter_handlers[] = {
    {.kind = COUNTS_ADD, .least = sizeof(counts_add), .entry = &evplan_counts_add_entry, .handle = evplan_fix_handle,
     .emits = counter_add_emits, .emit_count = 2},
};

static const ev_fold counter_folds[] = {
    {.kind = COUNTS_ADDED, .least = sizeof(counts_added), .entry = &evplan_counts_added_entry, .fold = evplan_fix_fold},
};

static const ev_selector counter_selectors[] = {
    {.name = "counts.totals", .offset = 0, .bytes = COUNTER_STATE_BYTES, .folds = counter_folds, .fold_count = 1},
};

static const ev_read counter_reads[] = {{.selector = "counts.totals", .bytes = COUNTER_STATE_BYTES}};

const ev_module evplan_counter_module = {.name = "counts.counter", .handlers = counter_handlers, .handler_count = 1,
                                  .reads = counter_reads, .read_count = 1, .selectors = counter_selectors,
                                  .selector_count = 1, .state_bytes = COUNTER_STATE_BYTES};

static const ev_emit desk_ask_emits[] = {
    {.kind = DESK_ANSWER, .most = 1, .entry = &evplan_desk_answer_entry},
    {.kind = DESK_WAITING, .most = 1, .entry = &evplan_desk_waiting_entry},
    {.kind = SLOT_FIRST, .most = 1, .entry = &evplan_counts_add_entry},
};

static const ev_emit desk_answer_emits[] = {{.kind = DESK_ANSWER, .most = 1, .entry = &evplan_desk_answer_entry}};

static const ev_handler desk_handlers[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evplan_desk_ask_entry, .handle = evplan_fix_handle,
     .emits = desk_ask_emits, .emit_count = 3},
    {.kind = SLOT_SECOND, .least = sizeof(counts_added), .entry = &evplan_counts_added_entry, .handle = evplan_fix_handle,
     .emits = desk_answer_emits, .emit_count = 1},
    {.kind = SLOT_THIRD, .least = sizeof(counts_refused), .entry = &evplan_counts_refused_entry, .handle = evplan_fix_handle,
     .emits = desk_answer_emits, .emit_count = 1},
};

static const ev_fold desk_book_folds[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evplan_desk_ask_entry, .fold = evplan_fix_fold},
    {.kind = DESK_WAITING, .least = sizeof(desk_waiting), .entry = &evplan_desk_waiting_entry, .fold = evplan_fix_fold},
    {.kind = DESK_ANSWER, .least = sizeof(desk_answer), .entry = &evplan_desk_answer_entry, .fold = evplan_fix_fold},
};

static const ev_fold desk_roster_folds[] = {
    {.kind = DESK_ROLL_PRESENT, .least = sizeof(roll_present), .entry = &evplan_roll_present_entry, .fold = evplan_fix_fold},
};

static const ev_selector desk_selectors[] = {
    {.name = "desk.book", .offset = 0, .bytes = DESK_BOOK_BYTES, .folds = desk_book_folds, .fold_count = 3},
    {.name = "desk.roster", .offset = DESK_BOOK_BYTES, .bytes = DESK_ROSTER_BYTES, .folds = desk_roster_folds,
     .fold_count = 1},
};

static const ev_read desk_reads[] = {
    {.selector = "desk.book", .bytes = DESK_BOOK_BYTES},
    {.selector = "desk.roster", .bytes = DESK_ROSTER_BYTES},
};

static const ev_entry *const desk_slots[] = {&evplan_counts_add_entry, &evplan_counts_added_entry, &evplan_counts_refused_entry};

const ev_module evplan_desk_module = {.name = "desk.desk", .handlers = desk_handlers, .handler_count = 3,
                               .reads = desk_reads, .read_count = 2, .selectors = desk_selectors,
                               .selector_count = 2, .slots = desk_slots, .slot_count = 3,
                               .state_bytes = DESK_STATE_BYTES};

static const ev_emit roll_started_emits[] = {{.kind = SLOT_FIRST, .most = 1, .entry = &evplan_roll_present_entry}};

static const ev_handler roll_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = evplan_fix_handle,
     .emits = roll_started_emits, .emit_count = 1},
};

static const ev_selector roll_selectors[] = {{.name = "roll.label", .offset = 0, .bytes = ROLL_LABEL_BYTES}};

static const ev_read roll_reads[] = {{.selector = "roll.label", .bytes = ROLL_LABEL_BYTES}};

static const ev_entry *const roll_slots[] = {&evplan_roll_present_entry};

const ev_module evplan_roll_module = {.name = "roll.call", .handlers = roll_handlers, .handler_count = 1,
                               .reads = roll_reads, .read_count = 1, .selectors = roll_selectors,
                               .selector_count = 1, .slots = roll_slots, .slot_count = 1,
                               .state_bytes = ROLL_LABEL_BYTES};

static const ev_fold stock_folds[] = {
    {.kind = STOCK_ROLL_PRESENT, .least = sizeof(roll_present), .entry = &evplan_roll_present_entry, .fold = evplan_fix_fold},
};

static const ev_selector stock_selectors[] = {
    {.name = "stock.seen", .offset = 0, .bytes = SMALL_STATE_BYTES, .folds = stock_folds, .fold_count = 1},
};

const ev_module evplan_stock_roster_module = {.name = "stock.roster", .selectors = stock_selectors, .selector_count = 1,
                                       .state_bytes = SMALL_STATE_BYTES};

static const ev_fold kiosk_copy_folds[] = {
    {.kind = FOREIGN_COUNTS_REFUSED, .least = sizeof(counts_refused), .entry = &evplan_counts_refused_entry,
     .fold = evplan_fix_fold},
};

static const ev_selector kiosk_copy_selectors[] = {
    {.name = "kiosk.copied", .offset = 0, .bytes = SMALL_STATE_BYTES, .folds = kiosk_copy_folds, .fold_count = 1},
};

const ev_module evplan_kiosk_copy_module = {.name = "kiosk.copy", .selectors = kiosk_copy_selectors, .selector_count = 1,
                                     .state_bytes = SMALL_STATE_BYTES};

static const ev_emit sale_emits[] = {{.kind = MONEY_NOTE, .most = 1, .entry = &evplan_money_note_entry}};

static const ev_handler sale_handlers[] = {
    {.kind = MONEY_SALE, .least = sizeof(fix_mark), .entry = &evplan_money_sale_entry, .handle = evplan_fix_handle,
     .emits = sale_emits, .emit_count = 1},
};

static const ev_fold note_folds[] = {
    {.kind = MONEY_NOTE, .least = sizeof(fix_mark), .entry = &evplan_money_note_entry, .fold = evplan_fix_fold},
};

static const ev_selector sale_selectors[] = {
    {.name = "money.book", .offset = 0, .bytes = SMALL_STATE_BYTES, .folds = note_folds, .fold_count = 1},
};

static const ev_read sale_reads[] = {
    {.selector = "money.book", .bytes = SMALL_STATE_BYTES},
    {.selector = "money.totals", .bytes = SMALL_STATE_BYTES},
};

const ev_module evplan_money_sales_module = {.name = "money.sales", .handlers = sale_handlers, .handler_count = 1,
                                      .reads = sale_reads, .read_count = 2, .selectors = sale_selectors,
                                      .selector_count = 1, .state_bytes = SMALL_STATE_BYTES};

static const ev_handler teller_handlers[] = {
    {.kind = BANK_PAID, .least = sizeof(fix_mark), .entry = &evplan_bank_paid_entry, .handle = evplan_fix_handle},
};

static const ev_fold paid_folds[] = {
    {.kind = BANK_PAID, .least = sizeof(fix_mark), .entry = &evplan_bank_paid_entry, .fold = evplan_fix_fold},
};

static const ev_selector teller_selectors[] = {
    {.name = "bank.ledger", .offset = 0, .bytes = SMALL_STATE_BYTES, .folds = paid_folds, .fold_count = 1},
};

static const ev_read teller_reads[] = {
    {.selector = "bank.ledger", .bytes = SMALL_STATE_BYTES},
    {.selector = "money.totals", .bytes = SMALL_STATE_BYTES},
};

const ev_module evplan_bank_teller_module = {.name = "bank.teller", .handlers = teller_handlers, .handler_count = 1,
                                      .reads = teller_reads, .read_count = 2, .selectors = teller_selectors,
                                      .selector_count = 1, .state_bytes = SMALL_STATE_BYTES};

static const ev_fold sale_folds[] = {
    {.kind = MONEY_SALE, .least = sizeof(fix_mark), .entry = &evplan_money_sale_entry, .fold = evplan_fix_fold},
};

static const ev_selector totals_selectors[] = {
    {.name = "money.totals", .offset = 0, .bytes = SMALL_STATE_BYTES, .folds = sale_folds, .fold_count = 1},
};

const ev_module evplan_money_totals_module = {.name = "money.totals_book", .selectors = totals_selectors,
                                       .selector_count = 1, .state_bytes = SMALL_STATE_BYTES};

static const ev_selector memo_selectors[] = {{.name = "roll.memo", .offset = 0, .bytes = MEMO_STATE_BYTES}};

static const ev_read memo_reads[] = {{.selector = "roll.memo", .bytes = MEMO_STATE_BYTES}};

const ev_module evplan_roll_memo_module = {.name = "roll.memo", .reads = memo_reads, .read_count = 1,
                                    .selectors = memo_selectors, .selector_count = 1,
                                    .state_bytes = MEMO_STATE_BYTES};

static const ev_fold roster_folds[] = {
    {.kind = SLOT_FIRST, .least = sizeof(roll_present), .entry = &evplan_roll_present_entry, .fold = evplan_fix_fold},
};

static const ev_selector roster_selectors[] = {
    {.name = "money.seen", .offset = 0, .bytes = SMALL_STATE_BYTES, .folds = roster_folds, .fold_count = 1},
};

const ev_module money_roster_module = {.name = "money.roster", .selectors = roster_selectors, .selector_count = 1,
                                       .slots = roll_slots, .slot_count = 1, .state_bytes = SMALL_STATE_BYTES};

static const ev_emit relay_emits[] = {{.kind = SLOT_FIRST, .most = 1, .entry = NULL}};

static const ev_handler relay_handlers[] = {
    {.kind = BANK_PAID, .least = sizeof(fix_mark), .entry = &evplan_bank_paid_entry, .handle = evplan_fix_handle,
     .emits = relay_emits, .emit_count = 1},
};

static const ev_entry *const relay_slots[] = {NULL};

const ev_module bank_relay_module = {.name = "bank.relay", .handlers = relay_handlers, .handler_count = 1,
                                     .slots = relay_slots, .slot_count = 1};

static const ev_emit chain_emits[CHAIN_KINDS - 1][1] = {
    {{.kind = CHAIN_FIRST + 1, .most = CHAIN_MOST, .entry = &chain_entries[1]}},
    {{.kind = CHAIN_FIRST + 2, .most = CHAIN_MOST, .entry = &chain_entries[2]}},
    {{.kind = CHAIN_FIRST + 3, .most = CHAIN_MOST, .entry = &chain_entries[3]}},
    {{.kind = CHAIN_FIRST + 4, .most = CHAIN_MOST, .entry = &chain_entries[4]}},
    {{.kind = CHAIN_FIRST + 5, .most = CHAIN_MOST, .entry = &chain_entries[5]}},
    {{.kind = CHAIN_FIRST + 6, .most = CHAIN_MOST, .entry = &chain_entries[6]}},
    {{.kind = CHAIN_FIRST + 7, .most = CHAIN_MOST, .entry = &chain_entries[7]}},
    {{.kind = CHAIN_FIRST + 8, .most = CHAIN_MOST, .entry = &chain_entries[8]}},
};

static const ev_handler chain_handlers[CHAIN_KINDS - 1] = {
    {CHAIN_FIRST + 0, sizeof(chain_link), &chain_entries[0], evplan_fix_handle, chain_emits[0], 1},
    {CHAIN_FIRST + 1, sizeof(chain_link), &chain_entries[1], evplan_fix_handle, chain_emits[1], 1},
    {CHAIN_FIRST + 2, sizeof(chain_link), &chain_entries[2], evplan_fix_handle, chain_emits[2], 1},
    {CHAIN_FIRST + 3, sizeof(chain_link), &chain_entries[3], evplan_fix_handle, chain_emits[3], 1},
    {CHAIN_FIRST + 4, sizeof(chain_link), &chain_entries[4], evplan_fix_handle, chain_emits[4], 1},
    {CHAIN_FIRST + 5, sizeof(chain_link), &chain_entries[5], evplan_fix_handle, chain_emits[5], 1},
    {CHAIN_FIRST + 6, sizeof(chain_link), &chain_entries[6], evplan_fix_handle, chain_emits[6], 1},
    {CHAIN_FIRST + 7, sizeof(chain_link), &chain_entries[7], evplan_fix_handle, chain_emits[7], 1},
};

const ev_module evplan_chain_relay_module = {.name = "link.relay", .handlers = chain_handlers,
                                      .handler_count = CHAIN_KINDS - 1};
