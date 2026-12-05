#ifndef SYSTEMS_MONEY_INVOICES_CATALOG_INVOICES_CATALOG_H
#define SYSTEMS_MONEY_INVOICES_CATALOG_INVOICES_CATALOG_H

#include <stddef.h>
#include <stdint.h>
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"
#include "systems/money/invoices/catalog/invoices_calls.h"
#include "systems/money/invoices/catalog/invoices_facts.h"
#include "systems/money/invoices/catalog/invoices_limits.h"

enum { INVOICES_SCOPE = 4 };

enum {
    INVOICES_FILE_ADDED = INVOICES_SCOPE * EV_SCOPE_KINDS + 0,
    INVOICES_READING_SET = INVOICES_SCOPE * EV_SCOPE_KINDS + 1,
    INVOICES_CORRECTED = INVOICES_SCOPE * EV_SCOPE_KINDS + 2,
    INVOICES_TEXT_SET = INVOICES_SCOPE * EV_SCOPE_KINDS + 3,
    INVOICES_MARKED = INVOICES_SCOPE * EV_SCOPE_KINDS + 4,
    INVOICES_PAYMENT_SET = INVOICES_SCOPE * EV_SCOPE_KINDS + 5,
    INVOICES_REJECTED = INVOICES_SCOPE * EV_SCOPE_KINDS + 6,
    INVOICES_SUBMIT_FILE = INVOICES_SCOPE * EV_SCOPE_KINDS + 7,
    INVOICES_SUBMIT_READING = INVOICES_SCOPE * EV_SCOPE_KINDS + 8,
    INVOICES_CORRECT = INVOICES_SCOPE * EV_SCOPE_KINDS + 9,
    INVOICES_LINK_PAYMENT = INVOICES_SCOPE * EV_SCOPE_KINDS + 10,
    INVOICES_UNLINK_PAYMENT = INVOICES_SCOPE * EV_SCOPE_KINDS + 11,
    INVOICES_MARK_NOT_INVOICE = INVOICES_SCOPE * EV_SCOPE_KINDS + 12,
    INVOICES_SET_PAYMENT = INVOICES_SCOPE * EV_SCOPE_KINDS + 13,
    INVOICES_ANSWERED_FILES = INVOICES_SCOPE * EV_SCOPE_KINDS + 14,
    INVOICES_ANSWERED_LIST = INVOICES_SCOPE * EV_SCOPE_KINDS + 15,
    INVOICES_RAISE_REFUSED = INVOICES_SCOPE * EV_SCOPE_KINDS + 16,
    INVOICES_CLOCK_TICK = INVOICES_SCOPE * EV_SCOPE_KINDS + 17,
    INVOICES_CALL_ASKED = INVOICES_SCOPE * EV_SCOPE_KINDS + 18,
    INVOICES_CALL_REPLY = INVOICES_SCOPE * EV_SCOPE_KINDS + 19,
    INVOICES_DECLARE_ROW = INVOICES_SCOPE * EV_SCOPE_KINDS + 20,
    INVOICES_CLOCK_WAKE = INVOICES_SCOPE * EV_SCOPE_KINDS + 21
};

enum { INVOICES_OWN_ENTRIES = 17, INVOICES_LIBRARIES = 3, INVOICES_ENTRIES = 21, INVOICES_FACTS = 7, INVOICES_TOOLS = 9 };

extern const ev_entry invoices_file_added_entry;
extern const ev_entry invoices_reading_set_entry;
extern const ev_entry invoices_corrected_entry;
extern const ev_entry invoices_text_set_entry;
extern const ev_entry invoices_marked_entry;
extern const ev_entry invoices_payment_set_entry;
extern const ev_entry invoices_rejected_entry;
extern const ev_entry invoices_submit_file_entry;
extern const ev_entry invoices_submit_reading_entry;
extern const ev_entry invoices_correct_entry;
extern const ev_entry invoices_link_payment_entry;
extern const ev_entry invoices_unlink_payment_entry;
extern const ev_entry invoices_mark_not_invoice_entry;
extern const ev_entry invoices_set_payment_entry;
extern const ev_entry invoices_answered_files_entry;
extern const ev_entry invoices_answered_list_entry;
extern const ev_entry invoices_raise_refused_entry;
extern const ev_catalog invoices_catalog;
extern const declare_tool invoices_rows[];
extern const declare_table invoices_table;

#endif
