#ifndef SYSTEMS_MONEY_BOOKS_CATALOG_BOOKS_CATALOG_H
#define SYSTEMS_MONEY_BOOKS_CATALOG_BOOKS_CATALOG_H

#include <stddef.h>
#include <stdint.h>
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"
#include "systems/money/books/catalog/books_facts.h"
#include "systems/money/books/catalog/books_calls.h"

enum { BOOKS_SCOPE = 5 };

enum {
    BOOKS_BANKBOOK_ACCOUNT_SET = BOOKS_SCOPE * EV_SCOPE_KINDS + 0,
    BOOKS_BANKBOOK_STATEMENT_SET = BOOKS_SCOPE * EV_SCOPE_KINDS + 1,
    BOOKS_BANKBOOK_LINE_SET = BOOKS_SCOPE * EV_SCOPE_KINDS + 2,
    BOOKS_BANKBOOK_TEXT_SET = BOOKS_SCOPE * EV_SCOPE_KINDS + 3,
    BOOKS_BANKBOOK_REJECTED = BOOKS_SCOPE * EV_SCOPE_KINDS + 4,
    BOOKS_BANKBOOK_VOIDED = BOOKS_SCOPE * EV_SCOPE_KINDS + 5,
    BOOKS_RECON_MEMBER_ADDED = BOOKS_SCOPE * EV_SCOPE_KINDS + 6,
    BOOKS_RECON_DISSOLVED = BOOKS_SCOPE * EV_SCOPE_KINDS + 7, BOOKS_RECON_TEXT_SET = BOOKS_SCOPE * EV_SCOPE_KINDS + 8,
    BOOKS_RECON_REJECTED = BOOKS_SCOPE * EV_SCOPE_KINDS + 9,
    BOOKS_FISCAL_DEVICE_SET = BOOKS_SCOPE * EV_SCOPE_KINDS + 10,
    BOOKS_FISCAL_REPORT_SET = BOOKS_SCOPE * EV_SCOPE_KINDS + 11,
    BOOKS_FISCAL_REJECTED = BOOKS_SCOPE * EV_SCOPE_KINDS + 12,
    BOOKS_MONTHEND_MARKED = BOOKS_SCOPE * EV_SCOPE_KINDS + 13,
    BOOKS_MONTHEND_CLOSED = BOOKS_SCOPE * EV_SCOPE_KINDS + 14,
    BOOKS_MONTHEND_REOPENED = BOOKS_SCOPE * EV_SCOPE_KINDS + 15,
    BOOKS_MONTHEND_CLASS_SET = BOOKS_SCOPE * EV_SCOPE_KINDS + 16,
    BOOKS_MONTHEND_REJECTED = BOOKS_SCOPE * EV_SCOPE_KINDS + 17,
    BOOKS_SET_ACCOUNT = BOOKS_SCOPE * EV_SCOPE_KINDS + 18, BOOKS_SUBMIT_STATEMENT = BOOKS_SCOPE * EV_SCOPE_KINDS + 19,
    BOOKS_SUBMIT_LINES = BOOKS_SCOPE * EV_SCOPE_KINDS + 20, BOOKS_SUGGEST = BOOKS_SCOPE * EV_SCOPE_KINDS + 21,
    BOOKS_APPLY_SUGGESTIONS = BOOKS_SCOPE * EV_SCOPE_KINDS + 22, BOOKS_MATCH = BOOKS_SCOPE * EV_SCOPE_KINDS + 23,
    BOOKS_UNMATCH = BOOKS_SCOPE * EV_SCOPE_KINDS + 24, BOOKS_VOID = BOOKS_SCOPE * EV_SCOPE_KINDS + 25,
    BOOKS_MONTHEND_CONFIRM = BOOKS_SCOPE * EV_SCOPE_KINDS + 26,
    BOOKS_MONTHEND_SET_DEVICE = BOOKS_SCOPE * EV_SCOPE_KINDS + 27,
    BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT = BOOKS_SCOPE * EV_SCOPE_KINDS + 28,
    BOOKS_MONTHEND_SET_SUPPLIER_CLASS = BOOKS_SCOPE * EV_SCOPE_KINDS + 29,
    BOOKS_MONTHEND_CLOSE = BOOKS_SCOPE * EV_SCOPE_KINDS + 30,
    BOOKS_MONTHEND_REOPEN = BOOKS_SCOPE * EV_SCOPE_KINDS + 31,
    BOOKS_ANSWERED_LINES = BOOKS_SCOPE * EV_SCOPE_KINDS + 32,
    BOOKS_ANSWERED_BATCH = BOOKS_SCOPE * EV_SCOPE_KINDS + 33,
    BOOKS_ANSWERED_MATCH = BOOKS_SCOPE * EV_SCOPE_KINDS + 34,
    BOOKS_ANSWERED_STATUS = BOOKS_SCOPE * EV_SCOPE_KINDS + 35, BOOKS_ANSWERED_PNL = BOOKS_SCOPE * EV_SCOPE_KINDS + 36,
    BOOKS_ANSWERED_DEVICES = BOOKS_SCOPE * EV_SCOPE_KINDS + 37,
    BOOKS_ANSWERED_EXPORT = BOOKS_SCOPE * EV_SCOPE_KINDS + 38,
    BOOKS_RAISE_REFUSED = BOOKS_SCOPE * EV_SCOPE_KINDS + 39, BOOKS_CLOCK_TICK = BOOKS_SCOPE * EV_SCOPE_KINDS + 40,
    BOOKS_CALL_ASKED = BOOKS_SCOPE * EV_SCOPE_KINDS + 41, BOOKS_CALL_REPLY = BOOKS_SCOPE * EV_SCOPE_KINDS + 42,
    BOOKS_DECLARE_ROW = BOOKS_SCOPE * EV_SCOPE_KINDS + 43,
    BOOKS_CLOCK_WAKE = BOOKS_SCOPE * EV_SCOPE_KINDS + 44
};

enum {
    BOOKS_OWN_ENTRIES = 40, BOOKS_LIBRARIES = 3, BOOKS_ENTRIES = 44, BOOKS_FACTS = 18, BOOKS_TOOLS = 21,
    BOOKS_FAMILY_TOOLS = 10, BOOKS_MONTHEND_TOOLS = 11
};

extern const ev_entry books_bankbook_account_set_entry;
extern const ev_entry books_bankbook_statement_set_entry;
extern const ev_entry books_bankbook_line_set_entry;
extern const ev_entry books_bankbook_text_set_entry;
extern const ev_entry books_bankbook_rejected_entry;
extern const ev_entry books_bankbook_voided_entry;
extern const ev_entry books_recon_member_added_entry;
extern const ev_entry books_recon_dissolved_entry;
extern const ev_entry books_recon_text_set_entry;
extern const ev_entry books_recon_rejected_entry;
extern const ev_entry books_fiscal_device_set_entry;
extern const ev_entry books_fiscal_report_set_entry;
extern const ev_entry books_fiscal_rejected_entry;
extern const ev_entry books_monthend_marked_entry;
extern const ev_entry books_monthend_closed_entry;
extern const ev_entry books_monthend_reopened_entry;
extern const ev_entry books_monthend_class_set_entry;
extern const ev_entry books_monthend_rejected_entry;
extern const ev_entry books_set_account_entry;
extern const ev_entry books_submit_statement_entry;
extern const ev_entry books_submit_lines_entry;
extern const ev_entry books_suggest_entry;
extern const ev_entry books_apply_suggestions_entry;
extern const ev_entry books_match_entry;
extern const ev_entry books_unmatch_entry;
extern const ev_entry books_void_entry;
extern const ev_entry books_monthend_confirm_entry;
extern const ev_entry books_monthend_set_device_entry;
extern const ev_entry books_monthend_submit_fiscal_report_entry;
extern const ev_entry books_monthend_set_supplier_class_entry;
extern const ev_entry books_monthend_close_entry;
extern const ev_entry books_monthend_reopen_entry;
extern const ev_entry books_answered_lines_entry;
extern const ev_entry books_answered_batch_entry;
extern const ev_entry books_answered_match_entry;
extern const ev_entry books_answered_status_entry;
extern const ev_entry books_answered_pnl_entry;
extern const ev_entry books_answered_devices_entry;
extern const ev_entry books_answered_export_entry;
extern const ev_entry books_raise_refused_entry;
extern const ev_catalog books_catalog;
extern const declare_tool books_rows[];
extern const declare_table books_table;

#endif
