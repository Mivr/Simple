#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/tests/fixtures/fixtures.h"

static const ev_emit counter_add_emits[] = {
    {.kind = COUNTS_ADDED, .most = 1, .entry = &evwire_counts_added_entry},
    {.kind = COUNTS_REFUSED, .most = 1, .entry = &evwire_counts_refused_entry},
};

static const ev_handler counter_handlers[] = {
    {.kind = COUNTS_ADD, .least = sizeof(counts_add), .entry = &evwire_counts_add_entry, .handle = fix_handle,
     .emits = counter_add_emits, .emit_count = 2},
};

static const ev_fold counter_folds[] = {
    {.kind = COUNTS_ADDED, .least = sizeof(counts_added), .entry = &evwire_counts_added_entry, .fold = fix_fold},
};

static const ev_selector counter_selectors[] = {
    {.name = "counts.totals", .offset = 0, .bytes = COUNTER_STATE_BYTES, .folds = counter_folds, .fold_count = 1},
};

static const ev_read counter_reads[] = {{.selector = "counts.totals", .bytes = COUNTER_STATE_BYTES}};

const ev_module evwire_counter_module = {.name = "counts.counter", .handlers = counter_handlers, .handler_count = 1,
                                  .reads = counter_reads, .read_count = 1, .selectors = counter_selectors,
                                  .selector_count = 1, .state_bytes = COUNTER_STATE_BYTES};

static const ev_emit desk_ask_emits[] = {
    {.kind = DESK_ANSWER, .most = 1, .entry = &evwire_desk_answer_entry},
    {.kind = DESK_WAITING, .most = 1, .entry = &evwire_desk_waiting_entry},
    {.kind = SLOT_FIRST, .most = 1, .entry = &evwire_counts_add_entry},
};

static const ev_emit desk_answer_emits[] = {{.kind = DESK_ANSWER, .most = 1, .entry = &evwire_desk_answer_entry}};

static const ev_handler desk_handlers[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evwire_desk_ask_entry, .handle = fix_handle,
     .emits = desk_ask_emits, .emit_count = 3},
    {.kind = SLOT_SECOND, .least = sizeof(counts_added), .entry = &evwire_counts_added_entry, .handle = fix_handle,
     .emits = desk_answer_emits, .emit_count = 1},
    {.kind = SLOT_THIRD, .least = sizeof(counts_refused), .entry = &evwire_counts_refused_entry, .handle = fix_handle,
     .emits = desk_answer_emits, .emit_count = 1},
};

static const ev_fold desk_book_folds[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evwire_desk_ask_entry, .fold = fix_fold},
    {.kind = DESK_WAITING, .least = sizeof(desk_waiting), .entry = &evwire_desk_waiting_entry, .fold = fix_fold},
    {.kind = DESK_ANSWER, .least = sizeof(desk_answer), .entry = &evwire_desk_answer_entry, .fold = fix_fold},
};

static const ev_fold desk_roster_folds[] = {
    {.kind = DESK_ROLL_PRESENT, .least = sizeof(roll_present), .entry = &evwire_roll_present_entry, .fold = fix_fold},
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

static const ev_entry *const desk_slots[] = {&evwire_counts_add_entry, &evwire_counts_added_entry, &evwire_counts_refused_entry};

const ev_module evwire_desk_module = {.name = "desk.desk", .handlers = desk_handlers, .handler_count = 3,
                               .reads = desk_reads, .read_count = 2, .selectors = desk_selectors,
                               .selector_count = 2, .slots = desk_slots, .slot_count = 3,
                               .state_bytes = DESK_STATE_BYTES};

static const ev_emit roll_started_emits[] = {{.kind = SLOT_FIRST, .most = 1, .entry = &evwire_roll_present_entry}};

static const ev_handler roll_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = fix_handle,
     .emits = roll_started_emits, .emit_count = 1},
};

static const ev_selector roll_selectors[] = {{.name = "roll.label", .offset = 0, .bytes = ROLL_LABEL_BYTES}};

static const ev_read roll_reads[] = {{.selector = "roll.label", .bytes = ROLL_LABEL_BYTES}};

static const ev_entry *const roll_slots[] = {&evwire_roll_present_entry};

const ev_module evwire_roll_module = {.name = "roll.call", .handlers = roll_handlers, .handler_count = 1,
                               .reads = roll_reads, .read_count = 1, .selectors = roll_selectors,
                               .selector_count = 1, .slots = roll_slots, .slot_count = 1,
                               .state_bytes = ROLL_LABEL_BYTES};

const ev_module roll_quiet_module = {.name = "roll.quiet"};

static const ev_fold money_sale_folds[] = {
    {.kind = MONEY_SALE, .least = sizeof(fix_mark), .entry = &money_sale_entry, .fold = fix_fold},
};

static const ev_selector money_book_selectors[] = {
    {.name = "money.book", .offset = 0, .bytes = MONEY_STATE_BYTES, .folds = money_sale_folds, .fold_count = 1},
};

static const ev_selector money_totals_selectors[] = {
    {.name = "money.totals", .offset = 0, .bytes = MONEY_STATE_BYTES, .folds = money_sale_folds, .fold_count = 1},
};

const ev_module money_sales_module = {.name = "money.sales", .selectors = money_book_selectors,
                                      .selector_count = 1, .state_bytes = MONEY_STATE_BYTES};

const ev_module evwire_money_sales_shared_module = {.name = "money.sales", .selectors = money_totals_selectors,
                                             .selector_count = 1, .state_bytes = MONEY_STATE_BYTES};

const ev_module money_sales_book_module = {.name = "money.sales_book", .selectors = money_totals_selectors,
                                           .selector_count = 1, .state_bytes = MONEY_STATE_BYTES};
