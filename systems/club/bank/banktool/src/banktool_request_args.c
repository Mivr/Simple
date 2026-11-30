#include <string.h>

#include "systems/club/bank/banktool/src/banktool_internal.h"

enum { INVOICE_ID_MAX = 999999999 };

static const char *const request_names[] = {"beneficiary_id", "iban", "amount", "reason", "due_date", "invoice_ids"};

static bool payee_arg(const banktool_run_t *run, const json_value_t *value, banktool_request_t *query,
                      core_buf_t *text) {
    uint8_t account[CLUB_ID_BYTES];
    core_str_t given, iban;
    if (json_get_str(value, &given) && wallet_id_from_text(given, account)) {
        query->payee = wallet_payee(run->wallet, account);
    }
    if (query->payee == NULL) return banktool_fail(text, "beneficiary_id: give a beneficiary_id from get_wallet.");
    iban = wallet_payee_iban(query->payee);
    if (iban.len > WALLET_IBAN_MAX) iban.len = WALLET_IBAN_MAX;
    memcpy(query->request.iban, iban.ptr, iban.len);
    query->request.iban_len = (uint8_t)iban.len;
    return true;
}

static char upper(char byte) {
    return byte >= 'a' && byte <= 'z' ? (char)(byte - 'a' + 'A') : byte;
}

static bool iban_copied(core_str_t given, payreq_request_t *request) {
    size_t position, kept = 0;
    for (position = 0; position < given.len; position++) {
        if (given.ptr[position] == ' ') continue;
        if (kept == WALLET_IBAN_MAX) return false;
        request->iban[kept++] = upper(given.ptr[position]);
    }
    request->iban_len = (uint8_t)kept;
    return true;
}

static bool iban_arg(const json_value_t *value, banktool_request_t *query, core_buf_t *text) {
    core_str_t given;
    if (json_get_str(value, &given) && iban_copied(given, &query->request) &&
        wallet_iban_ok((core_str_t){query->request.iban, query->request.iban_len})) {
        return true;
    }
    return banktool_fail(
        text, "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.");
}

static bool beneficiary_arg(const banktool_run_t *run, const json_value_t *args, banktool_request_t *query,
                            core_buf_t *text) {
    const json_value_t *by_id = banktool_arg(args, "beneficiary_id"), *by_iban = banktool_arg(args, "iban");
    if ((by_id == NULL) == (by_iban == NULL)) return banktool_fail(text, "give either beneficiary_id or iban.");
    if (by_id != NULL) return payee_arg(run, by_id, query, text);
    return iban_arg(by_iban, query, text);
}

static bool amount_arg(const json_value_t *args, banktool_request_t *query, core_buf_t *text) {
    const json_value_t *given = banktool_arg(args, "amount");
    core_str_t number;
    int64_t cents = 0;
    if (given == NULL) return banktool_fail(text, "amount: required.");
    if (!json_number_text(given, &number) || !banktool_cents_from_number(number, PAYREQ_MAX_CENTS, &cents) ||
        cents < 1) {
        return banktool_fail(text, "amount: give euro from 0.01 to 100000 with at most two decimals.");
    }
    query->request.amount_cents = (int32_t)cents;
    return true;
}

static bool reason_arg(const banktool_run_t *run, const json_value_t *args, banktool_request_t *query,
                       core_buf_t *text) {
    const json_value_t *given = banktool_arg(args, "reason");
    core_str_t reason;
    if (given == NULL) return banktool_fail(text, "reason: required.");
    if (!json_get_str(given, &reason) || reason.len == 0 || reason.len > PAYREQ_REASON_MAX ||
        !banktool_printable(reason)) {
        return banktool_fail(text, "reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 "
                                   "Latin letters).");
    }
    memcpy(run->ctx->reason, reason.ptr, reason.len);
    query->request.reason_len = (uint16_t)reason.len;
    return true;
}

static bool due_arg(const banktool_run_t *run, const json_value_t *args, banktool_request_t *query, core_buf_t *text) {
    int32_t day = 0;
    if (!banktool_required(banktool_arg_date(args, "due_date", &day, text), "due_date", text)) return false;
    if (!banktool_due_window(day, run->today, text)) return false;
    query->request.due_day = day;
    return true;
}

static bool listed_before(const uint32_t *ids, size_t count, uint32_t invoice) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (ids[position] == invoice) return true;
    }
    return false;
}

static bool ids_read(const json_value_t *given, uint32_t *ids, size_t *count) {
    size_t position, length = json_len(given);
    if (json_type(given) != JSON_ARRAY || length == 0 || length > BANKTOOL_INVOICES_MAX) return false;
    for (position = 0; position < length; position++) {
        uint32_t invoice = 0;
        if (!banktool_whole_number(json_at(given, position), INVOICE_ID_MAX, &invoice) || invoice == 0) return false;
        if (listed_before(ids, position, invoice)) return false;
        ids[position] = invoice;
    }
    *count = length;
    return true;
}

static bool invoices_arg(const banktool_run_t *run, const json_value_t *args, banktool_request_t *query,
                         core_buf_t *text) {
    const json_value_t *given = banktool_arg(args, "invoice_ids");
    size_t position;
    query->n_invoices = 0;
    if (given == NULL) return true;
    if (!ids_read(given, run->ctx->invoices, &query->n_invoices)) {
        query->n_invoices = 0;
        return banktool_fail(text, "invoice_ids: give 1 to 16 different invoice ids.");
    }
    for (position = 0; position < query->n_invoices; position++) {
        if (invoices_exists(run->invoices, run->ctx->invoices[position])) continue;
        banktool_put(text, "invoice_ids: no invoice ");
        banktool_put_u64(text, run->ctx->invoices[position]);
        return banktool_fail(text, ".");
    }
    return true;
}

bool banktool_request_args(const banktool_run_t *run, const json_value_t *args, banktool_request_t *query,
                           core_buf_t *text) {
    memset(query, 0, sizeof *query);
    if (!banktool_args_object(args, text)) return false;
    if (!banktool_args_known(args, request_names, sizeof request_names / sizeof request_names[0], text)) return false;
    if (!beneficiary_arg(run, args, query, text) || !amount_arg(args, query, text)) return false;
    if (!reason_arg(run, args, query, text) || !due_arg(run, args, query, text)) return false;
    return invoices_arg(run, args, query, text);
}
