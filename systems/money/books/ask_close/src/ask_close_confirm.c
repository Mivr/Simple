#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/books/ask_close/src/ask_close_glue.h"

static const char *const ask_close_mark_words[] = {"confirm", "waive", "withdraw"};
static const char *const ask_close_kind_words[] = {"payments", "vat"};
static const args_keys ask_close_marks = {.names = ask_close_mark_words, .count = 3};
static const args_keys ask_close_kinds = {.names = ask_close_kind_words, .count = 2};
static const char ask_close_account_text[] = "account: give an account label or id from books accounts.";

typedef struct ask_close_wanted {
    books_monthend_confirm request;
    uint8_t account;
    uint8_t device;
    uint8_t has_note;
    uint8_t reserved[5];
} ask_close_wanted;

static void ask_close_item(const ask_close_run *run, uint8_t *item) {
    static const char text[] = "item: give one of statements, fiscal, invoices, bank_matched, cash, shifts, "
                               "paper_invoices_scanned, undocumented_reviewed or package_sent.";
    args_field field = {.name = "item", .missing = "item: required.", .wrong = text};
    core_str_t name = {NULL, 0};
    if (args_string(run->reader, &field, &name) != ARGS_GIVEN) return;
    if (!monthend_item_from_name(name, item)) args_fail(run->reader, text);
}

static void ask_close_account(const ask_close_run *run, uint8_t *account) {
    args_field field = {.name = "account", .wrong = ask_close_account_text, .low = 1, .high = BOOKS_ACCOUNTS_MAX};
    args_ref given = {0};
    if (argpick_close_account(run->reader, &field, &given) != ARGS_GIVEN) return;
    if (given.by_name != 0u) *account = bankbook_account_by_label(run->reads->book, given.name);
    if (given.by_name == 0u && bankbook_account(run->reads->book, (uint32_t)given.number) != NULL) {
        *account = (uint8_t)given.number;
    }
    if (*account == 0u) args_fail(run->reader, ask_close_account_text);
}

static void ask_close_choices(const ask_close_run *run, ask_close_wanted *wanted) {
    args_field mark = {.name = "mark", .wrong = "mark: give confirm, waive or withdraw."};
    args_field kind = {.name = "kind", .wrong = "kind: give payments or vat."};
    args_field note = {.name = "note", .wrong = "note: give 1 to 48 bytes of text without line breaks.", .low = 1,
                       .high = BOOKS_MARK_NOTE_MAX};
    core_str_t text = {NULL, 0};
    wanted->request.action = ask_close_chosen(run, &mark, &ask_close_marks, BOOKS_MARK_CONFIRM);
    ask_close_account(run, &wanted->account);
    (void)ask_close_device(run, NULL, &wanted->device);
    wanted->request.report = ask_close_chosen(run, &kind, &ask_close_kinds, BOOKS_REPORT_BOTH);
    if (argtext_printable(run->reader, &note, &text) != ARGS_GIVEN) return;
    wanted->has_note = 1;
    wanted->request.note_len = (uint8_t)text.len;
    memcpy(wanted->request.note, text.ptr, text.len);
}

static void ask_close_item_said(const ask_close_run *run, uint8_t item, const char *rest) {
    if (args_failing(run->reader)) return;
    args_fail(run->reader, "mark: ");
    core_buf_put_str(run->reader->text, monthend_item_name(item));
    core_buf_put_str(run->reader->text, core_str_from_cstr(rest));
}

static void ask_close_mark_fits(const ask_close_run *run, const books_monthend_confirm *request) {
    bool by_person = request->item >= BOOKS_ITEM_PAPER_INVOICES_SCANNED;
    if (request->action == BOOKS_MARK_CONFIRM && !by_person) {
        ask_close_item_said(run, request->item, " is computed; waive it instead.");
    }
    if (request->action == BOOKS_MARK_WAIVE && by_person) {
        ask_close_item_said(run, request->item, " is confirmed by a person; it cannot be waived.");
    }
}

static void ask_close_subject_fits(const ask_close_run *run, const ask_close_wanted *wanted) {
    const books_monthend_confirm *request = &wanted->request;
    bool waiver_side = request->action != BOOKS_MARK_CONFIRM;
    if (wanted->account != 0u && (request->item != BOOKS_ITEM_STATEMENTS || !waiver_side)) {
        args_fail(run->reader, "account: only to waive statements.");
    }
    if (wanted->device != 0u && (request->item != BOOKS_ITEM_FISCAL || !waiver_side)) {
        args_fail(run->reader, "device: only to waive fiscal.");
    }
    if (request->report != BOOKS_REPORT_BOTH && wanted->device == 0u) args_fail(run->reader, "kind: only with device.");
}

static void ask_close_combination(const ask_close_run *run, const ask_close_wanted *wanted) {
    const books_monthend_confirm *request = &wanted->request;
    if (args_failing(run->reader)) return;
    ask_close_mark_fits(run, request);
    ask_close_subject_fits(run, wanted);
    if (request->action == BOOKS_MARK_WAIVE && wanted->has_note == 0u) args_fail(run->reader, "note: required to waive.");
    if (request->action == BOOKS_MARK_WITHDRAW && wanted->has_note != 0u) {
        args_fail(run->reader, "note: not with withdraw.");
    }
}

void ask_close_confirm(const ask_close_run *run) {
    static const char *const names[] = {"month", "item", "mark", "account", "device", "kind", "note"};
    ask_close_wanted wanted;
    ask_close_month month;
    memset(&wanted, 0, sizeof wanted);
    (void)ask_close_keys(run, names, 7);
    ask_close_month_of(run, false, &month);
    ask_close_item(run, &wanted.request.item);
    ask_close_choices(run, &wanted);
    ask_close_combination(run, &wanted);
    if (ask_close_settled(run)) return;
    wanted.request.call = *run->call;
    wanted.request.month_day = month.month_day;
    wanted.request.subject = wanted.account != 0u ? wanted.account : wanted.device;
    (void)ask_close_emit_books_monthend_confirm(run->out, &wanted.request);
}

static void ask_close_class_of(const ask_close_run *run, uint8_t *supplier_class) {
    static const char words[] = "class: give one of stock, rent, utilities, security, services, marketing, "
                                "equipment, fees, other or none.";
    args_field field = {.name = "class", .missing = "class: required.", .wrong = words};
    core_str_t name = {NULL, 0};
    if (args_string(run->reader, &field, &name) != ARGS_GIVEN) return;
    if (!monthend_class_from_name(name, supplier_class)) args_fail(run->reader, words);
}

void ask_close_class(const ask_close_run *run) {
    static const char *const names[] = {"eik", "class"};
    args_field eik = {.name = "eik", .missing = "eik: required.", .wrong = "eik: give 9 or 13 digits of a valid EIK."};
    books_monthend_set_supplier_class request;
    core_str_t code = {NULL, 0};
    memset(&request, 0, sizeof request);
    (void)ask_close_keys(run, names, 2);
    (void)argcode_eik_checked(run->reader, &eik, &code);
    ask_close_class_of(run, &request.supplier_class);
    if (ask_close_settled(run)) return;
    request.call = *run->call;
    request.eik_len = (uint8_t)code.len;
    memcpy(request.eik, code.ptr, code.len);
    (void)ask_close_emit_books_monthend_set_supplier_class(run->out, &request);
}
