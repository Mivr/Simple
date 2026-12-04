#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum { INVOICES_ASK_LIST_KEYS = 5, INVOICES_ASK_GET_KEYS = 2, INVOICES_ASK_STATUSES = 4 };

static const char *const invoices_ask_list_names[INVOICES_ASK_LIST_KEYS] = {"status", "from_date", "to_date", "supplier",
                                                                            "offset"};
static const char *const invoices_ask_get_names[INVOICES_ASK_GET_KEYS] = {"invoice_id", "md5"};
static const char *const invoices_ask_status_words[INVOICES_ASK_STATUSES] = {"unpaid", "paid", "all", "problems"};
static const args_keys invoices_ask_statuses = {.names = invoices_ask_status_words, .count = INVOICES_ASK_STATUSES};

static const args_field invoices_ask_status_field = {.name = "status",
                                                     .wrong = "status: give unpaid, paid, all or problems."};
static const args_field invoices_ask_from_field = {
    .name = "from_date", .wrong = "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
static const args_field invoices_ask_to_field = {
    .name = "to_date", .wrong = "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
static const args_field invoices_ask_supplier_field = {
    .name = "supplier", .wrong = "supplier: give 1 to 120 bytes: the EIK, or part of the name.", .low = 1,
    .high = INVOICES_SUPPLIER_FILTER_MAX};
static const args_field invoices_ask_get_md5_field = {
    .name = "md5", .wrong = "md5: give the file's MD5 checksum as 32 hexadecimal digits."};

static void invoices_ask_status(const invoices_ask_run *run, invoices_answered_list *answered) {
    argpick_choice choice = {.words = &invoices_ask_statuses};
    if (argpick_exact_word(run->reader, &invoices_ask_status_field, &choice) != ARGS_GIVEN) return;
    answered->status = (uint8_t)(INVOICES_LIST_UNPAID + choice.choice);
}

static void invoices_ask_dates(const invoices_ask_run *run, invoices_answered_list *answered) {
    (void)argday_day_2000(run->reader, &invoices_ask_from_field, &answered->from_day);
    (void)argday_day_2000(run->reader, &invoices_ask_to_field, &answered->to_day);
    if (answered->from_day != 0 && answered->to_day != 0 && answered->to_day < answered->from_day) {
        args_fail(run->reader, "to_date: must not be before from_date.");
    }
}

void invoices_ask_list(const invoices_ask_run *run) {
    invoices_answered_list answered;
    core_str_t supplier = {NULL, 0};
    memset(&answered, 0, sizeof answered);
    answered.status = INVOICES_LIST_UNPAID;
    if (invoices_ask_keys(run, invoices_ask_list_names, INVOICES_ASK_LIST_KEYS)) {
        invoices_ask_status(run, &answered);
        invoices_ask_dates(run, &answered);
        (void)argtext_printable(run->reader, &invoices_ask_supplier_field, &supplier);
        invoices_ask_offset(run, &answered.offset);
    }
    if (invoices_ask_settled(run)) return;
    invoices_ask_answer_list(run, &answered, supplier);
}

static void invoices_ask_found(const invoices_ask_run *run, core_str_t digits, invoices_answered_list *answered) {
    if (!invoices_ask_checksum(digits, answered->checksum)) return;
    answered->by_md5 = 1;
    answered->invoice = money_invoices_by_checksum(run->invoices, answered->checksum);
}

void invoices_ask_get(const invoices_ask_run *run) {
    invoices_answered_list answered;
    core_str_t digits = {NULL, 0};
    args_rc invoice = ARGS_FAILED;
    args_rc md5 = ARGS_FAILED;
    memset(&answered, 0, sizeof answered);
    if (invoices_ask_keys(run, invoices_ask_get_names, INVOICES_ASK_GET_KEYS)) {
        invoice = invoices_ask_invoice(run, NULL, &answered.invoice);
        md5 = argcode_md5(run->reader, &invoices_ask_get_md5_field, &digits);
        if ((invoice == ARGS_GIVEN) == (md5 == ARGS_GIVEN)) args_fail(run->reader, "give either invoice_id or md5.");
    }
    if (invoices_ask_settled(run)) return;
    if (md5 == ARGS_GIVEN) invoices_ask_found(run, digits, &answered);
    invoices_ask_answer_list(run, &answered, (core_str_t){NULL, 0});
}
