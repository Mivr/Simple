#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

static const char *const bank_ask_request_names[] = {"beneficiary_id", "iban",     "amount",
                                                     "reason",         "due_date", "invoice_ids"};

static const char bank_ask_payee_text[] = "beneficiary_id: give a beneficiary_id from get_wallet.";

static const args_field bank_ask_payee_field = {.name = "beneficiary_id", .missing = NULL,
                                                .wrong = bank_ask_payee_text, .bad = NULL, .low = 0, .high = 0};

static const args_field bank_ask_iban_field = {
    .name = "iban", .missing = NULL,
    .wrong = "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.",
    .bad = NULL, .low = 0, .high = 0};

static const args_field bank_ask_amount_field = {
    .name = "amount", .missing = "amount: required.",
    .wrong = "amount: give euro from 0.01 to 100000 with at most two decimals.", .bad = NULL, .low = 1,
    .high = BANK_REQUEST_MAX_CENTS};

static const args_field bank_ask_reason_field = {
    .name = "reason", .missing = "reason: required.",
    .wrong = "reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 Latin letters).",
    .bad = NULL, .low = 1, .high = BANK_REASON_MAX};

static const args_field bank_ask_due_field = {
    .name = "due_date", .missing = "due_date: required.",
    .wrong = "due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field bank_ask_invoices_field = {.name = "invoice_ids", .missing = NULL,
                                                   .wrong = "invoice_ids: give 1 to 16 different invoice ids.",
                                                   .bad = NULL, .low = 1, .high = BANK_ASK_INVOICE_ID_MAX};

static void bank_ask_keep_iban(bank_payreq_request *request, core_str_t iban) {
    size_t length = iban.len < BANK_IBAN_MAX ? iban.len : BANK_IBAN_MAX;
    memset(request->iban, 0, sizeof request->iban);
    if (length > 0u) memcpy(request->iban, iban.ptr, length);
    request->iban_len = (uint8_t)length;
}

static void bank_ask_payee(const bank_ask_run *run, bank_ask_asking *asking) {
    uint8_t account[BANK_ID_BYTES];
    core_str_t given = {NULL, 0};
    if (argtext_wallet_id(run->reader, &bank_ask_payee_field, &given) != ARGS_GIVEN) return;
    if (wallet_id_from_text(given, account)) asking->payee = wallet_payee_find(run->books->wallet, account);
    if (asking->payee == NULL) {
        args_fail(run->reader, bank_ask_payee_text);
        return;
    }
    bank_ask_keep_iban(&asking->request, wallet_payee_iban(asking->payee));
}

static void bank_ask_iban(const bank_ask_run *run, bank_ask_asking *asking) {
    core_str_t iban = {NULL, 0};
    if (argcode_iban_checked(run->reader, &bank_ask_iban_field, &iban) != ARGS_GIVEN) return;
    bank_ask_keep_iban(&asking->request, iban);
}

static void bank_ask_beneficiary(const bank_ask_run *run, bank_ask_asking *asking) {
    bool by_id = args_value(run->reader, "beneficiary_id") != NULL;
    bool by_iban = args_value(run->reader, "iban") != NULL;
    if (args_failing(run->reader)) return;
    if (by_id == by_iban) {
        args_fail(run->reader, "give either beneficiary_id or iban.");
    } else if (by_id) {
        bank_ask_payee(run, asking);
    } else {
        bank_ask_iban(run, asking);
    }
}

static void bank_ask_due(const bank_ask_run *run, bank_payreq_request *request) {
    int64_t last = (int64_t)run->today + BANK_ASK_DUE_DAYS_MAX;
    if (argday_day_2000(run->reader, &bank_ask_due_field, &request->due_day) != ARGS_GIVEN) return;
    if (request->due_day >= run->today && (int64_t)request->due_day <= last) return;
    args_fail(run->reader, "due_date: give a date from today to ");
    bank_ask_put_day(run->reader->text, last);
    core_buf_put_char(run->reader->text, '.');
}

static void bank_ask_invoices(const bank_ask_run *run, bank_payreq_request *request) {
    argpick_ids ids = {.least = 1, .most = BANK_INVOICES_MAX, .ids = NULL, .used = 0};
    if (argpick_distinct_ids(run->reader, &bank_ask_invoices_field, &ids) != ARGS_GIVEN) return;
    for (uint32_t index = 0; index < ids.used && index < BANK_INVOICES_MAX; index++) {
        if (!money_invoices_exists(run->books->invoices, ids.ids[index])) {
            bank_ask_fail_number(run->reader, "invoice_ids: no invoice ", ids.ids[index], ".");
            return;
        }
        request->invoices[index] = ids.ids[index];
        request->invoice_count = (uint8_t)(index + 1u);
    }
}

void bank_ask_request_payment(const bank_ask_run *run) {
    bank_ask_asking asking = {.payee = NULL};
    int64_t cents = 0;
    memset(&asking.request, 0, sizeof asking.request);
    asking.request.call = *run->call;
    bank_ask_known(run, bank_ask_request_names, 6);
    bank_ask_beneficiary(run, &asking);
    (void)argnum_euro_9(run->reader, &bank_ask_amount_field, &cents);
    (void)argtext_printable(run->reader, &bank_ask_reason_field, &asking.reason);
    bank_ask_due(run, &asking.request);
    bank_ask_invoices(run, &asking.request);
    if (bank_ask_refused(run)) return;
    asking.request.amount_cents = (int32_t)cents;
    asking.request.reason_len = (uint16_t)asking.reason.len;
    bank_ask_send_request(run, &asking);
}
