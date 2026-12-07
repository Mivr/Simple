#ifndef LIB_RT_EVWIRE_TESTS_FIXTURES_FIXTURES_H
#define LIB_RT_EVWIRE_TESTS_FIXTURES_FIXTURES_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    FIX_SCOPE_BASE = EV_SCOPE_KINDS,
    COUNTS_ADD = FIX_SCOPE_BASE + 0,
    COUNTS_ADDED = FIX_SCOPE_BASE + 1,
    COUNTS_REFUSED = FIX_SCOPE_BASE + 2,
    COUNTS_ROLL_PRESENT = FIX_SCOPE_BASE + 3,
    DESK_ASK = FIX_SCOPE_BASE + 0,
    DESK_WAITING = FIX_SCOPE_BASE + 1,
    DESK_ANSWER = FIX_SCOPE_BASE + 2,
    DESK_ROLL_PRESENT = FIX_SCOPE_BASE + 3,
    FOREIGN_COUNTS_ADD = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    FOREIGN_COUNTS_ADDED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    FOREIGN_COUNTS_REFUSED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2,
    SLOT_FIRST = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    SLOT_SECOND = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    SLOT_THIRD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    MONEY_SALE = FIX_SCOPE_BASE + 0,
    MONEY_ROLL_PRESENT = FIX_SCOPE_BASE + 1,
    BANK_PAID = 2 * EV_SCOPE_KINDS + 0,
    BANK_ROLL_PRESENT = 2 * EV_SCOPE_KINDS + 1
};

enum { DEMO_KIOSK = 0, DEMO_TALLY = 1 };

enum { COUNTER_STATE_BYTES = 520, DESK_BOOK_BYTES = 72, DESK_ROSTER_BYTES = 128, ROLL_LABEL_BYTES = 36 };

enum { DESK_STATE_BYTES = DESK_BOOK_BYTES + DESK_ROSTER_BYTES, MONEY_STATE_BYTES = 16 };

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

extern const ev_entry evwire_counts_add_entry;
extern const ev_entry evwire_counts_added_entry;
extern const ev_entry evwire_counts_refused_entry;
extern const ev_entry evwire_roll_present_entry;
extern const ev_entry evwire_desk_ask_entry;
extern const ev_entry evwire_desk_waiting_entry;
extern const ev_entry evwire_desk_answer_entry;
extern const ev_entry money_sale_entry;
extern const ev_entry evwire_bank_paid_entry;
extern const ev_entry bank_note_entry;

extern const ev_catalog evwire_roll_library;
extern const ev_catalog evwire_counts_catalog;
extern const ev_catalog evwire_desk_catalog;
extern const ev_catalog kiosk_foreign_catalog;
extern const ev_catalog evwire_money_catalog;
extern const ev_catalog evwire_bank_catalog;

extern const ev_module evwire_counter_module;
extern const ev_module evwire_desk_module;
extern const ev_module evwire_roll_module;
extern const ev_module roll_quiet_module;
extern const ev_module money_sales_module;
extern const ev_module evwire_money_sales_shared_module;
extern const ev_module money_sales_book_module;

extern const ev_system evwire_kiosk_system;
extern const ev_system evwire_tally_system;
extern const ev_system evwire_money_system;
extern const ev_application evwire_demo_application;
extern const ev_application money_application;

void fix_handle(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
void fix_fold(void *state, const ev_head *head, const unsigned char *payload);

#endif
