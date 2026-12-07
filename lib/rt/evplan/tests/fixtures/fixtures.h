#ifndef LIB_RT_EVPLAN_TESTS_FIXTURES_FIXTURES_H
#define LIB_RT_EVPLAN_TESTS_FIXTURES_FIXTURES_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    FIX_FIRST = EV_SCOPE_KINDS,
    FIX_SECOND = 2 * EV_SCOPE_KINDS,
    FIX_FOREIGN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    FIX_SLOT = EV_SCOPE_SLOT * EV_SCOPE_KINDS
};

enum {
    COUNTS_ADD = FIX_FIRST + 0,
    COUNTS_ADDED = FIX_FIRST + 1,
    COUNTS_REFUSED = FIX_FIRST + 2,
    COUNTS_ROLL_PRESENT = FIX_FIRST + 3,
    DESK_ASK = FIX_FIRST + 0,
    DESK_WAITING = FIX_FIRST + 1,
    DESK_ANSWER = FIX_FIRST + 2,
    DESK_ROLL_PRESENT = FIX_FIRST + 3,
    STOCK_ROLL_PRESENT = FIX_FIRST + 0,
    FOREIGN_COUNTS_ADD = FIX_FOREIGN + 0,
    FOREIGN_COUNTS_ADDED = FIX_FOREIGN + 1,
    FOREIGN_COUNTS_REFUSED = FIX_FOREIGN + 2,
    SLOT_FIRST = FIX_SLOT + 0,
    SLOT_SECOND = FIX_SLOT + 1,
    SLOT_THIRD = FIX_SLOT + 2,
    MONEY_SALE = FIX_FIRST + 0,
    MONEY_NOTE = FIX_FIRST + 1,
    MONEY_ROLL_PRESENT = FIX_FIRST + 2,
    BANK_PAID = FIX_SECOND + 0,
    BANK_SLIP = FIX_SECOND + 1,
    BANK_STUB = FIX_SECOND + 2,
    BANK_ROLL_PRESENT = FIX_SECOND + 3,
    COUNTS_NOTED = FIX_FIRST + 4,
    FOREIGN_COUNTS_NOTED = FIX_FOREIGN + 3,
    CHAIN_FIRST = FIX_FIRST + 0
};

enum { CHAIN_KINDS = 9, CHAIN_TAIL_BYTES = 65496, CHAIN_MOST = 64 };

enum { DEMO_KIOSK = 0, DEMO_TALLY = 1, FLEET_DEPOT = 2, LEDGER_MONEY = 0 };

enum { LEDGER_MONEY_SUBSYSTEM = 0, LEDGER_BANK_SUBSYSTEM = 1 };

enum { FLEET_INTO_DEPOT = 4, FLEET_FROM_DEPOT = 5 };

enum { COUNTER_STATE_BYTES = 520, DESK_BOOK_BYTES = 72, DESK_ROSTER_BYTES = 128, ROLL_LABEL_BYTES = 36 };

enum { DESK_STATE_BYTES = DESK_BOOK_BYTES + DESK_ROSTER_BYTES, SMALL_STATE_BYTES = 16, MEMO_STATE_BYTES = 8 };

typedef struct counts_add {
    uint64_t ticket;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint8_t reserved[6];
} counts_add;

typedef struct counts_added {
    uint64_t ticket;
    int64_t total;
    uint32_t counter;
    uint32_t reserved;
} counts_added;

typedef struct counts_refused {
    uint64_t ticket;
    uint32_t counter;
    uint16_t reason;
    uint16_t reserved;
} counts_refused;

typedef struct roll_present {
    uint64_t starts;
    uint16_t system;
    uint16_t base;
    uint16_t label_bytes;
    uint16_t reserved;
} roll_present;

typedef struct desk_ask {
    uint32_t request;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint8_t reserved[2];
} desk_ask;

typedef struct desk_waiting {
    uint32_t request;
    uint32_t reserved;
} desk_waiting;

typedef struct desk_answer {
    int64_t total;
    uint32_t counter;
    uint32_t request;
    uint16_t outcome;
    uint8_t reserved[6];
} desk_answer;

typedef struct fix_mark {
    uint64_t value;
} fix_mark;

typedef struct chain_link {
    uint32_t text_bytes;
    uint32_t reserved;
} chain_link;

extern const ev_entry evplan_counts_add_entry;
extern const ev_entry evplan_counts_added_entry;
extern const ev_entry evplan_counts_refused_entry;
extern const ev_entry evplan_roll_present_entry;
extern const ev_entry evplan_desk_ask_entry;
extern const ev_entry evplan_desk_waiting_entry;
extern const ev_entry evplan_desk_answer_entry;
extern const ev_entry evplan_money_sale_entry;
extern const ev_entry evplan_money_note_entry;
extern const ev_entry evplan_bank_paid_entry;
extern const ev_entry evplan_bank_slip_entry;
extern const ev_entry evplan_bank_stub_entry;
extern const ev_entry counts_noted_entry;
extern const ev_entry chain_entries[CHAIN_KINDS];

extern const ev_catalog evplan_roll_library;
extern const ev_catalog evplan_counts_catalog;
extern const ev_catalog evplan_desk_catalog;
extern const ev_catalog evplan_kiosk_foreign_catalog;
extern const ev_catalog evplan_stock_catalog;
extern const ev_catalog evplan_money_catalog;
extern const ev_catalog evplan_bank_catalog;
extern const ev_catalog counts_noted_catalog;
extern const ev_entry counts_blank_entry;
extern const ev_catalog counts_blank_catalog;
extern const ev_catalog kiosk_foreign_blank_catalog;
extern const ev_catalog kiosk_foreign_noted_catalog;
extern const ev_catalog evplan_chain_catalog;

extern const ev_module evplan_counter_module;
extern const ev_module evplan_desk_module;
extern const ev_module evplan_roll_module;
extern const ev_module evplan_stock_roster_module;
extern const ev_module evplan_kiosk_copy_module;
extern const ev_module evplan_money_sales_module;
extern const ev_module evplan_bank_teller_module;
extern const ev_module evplan_money_totals_module;
extern const ev_module evplan_roll_memo_module;
extern const ev_module money_roster_module;
extern const ev_module bank_relay_module;
extern const ev_module evplan_chain_relay_module;

extern const ev_instance evplan_kiosk_copy_instance;
extern const ev_system evplan_kiosk_system;
extern const ev_system evplan_tally_system;
extern const ev_system evplan_depot_system;
extern const ev_system evplan_money_system;
extern const ev_application evplan_demo_application;
extern const ev_application evplan_fleet_application;
extern const ev_application evplan_ledger_application;
extern const ev_application evplan_wide_application;
extern const ev_application chain_application;
extern const unsigned char wide_sales_initial[SMALL_STATE_BYTES];

void evplan_fix_handle(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
void evplan_fix_fold(void *state, const ev_head *head, const unsigned char *payload);

#endif
