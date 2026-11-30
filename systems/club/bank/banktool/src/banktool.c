#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/banktool/src/banktool_internal.h"

_Static_assert(PAYREQ_CAP == 2048, "the schemas and the request_id and offset errors say 2048");
_Static_assert(PAYREQ_REASON_MAX == 140, "the description, the schema and the reason error say 140 bytes");
_Static_assert(PAYREQ_MAX_CENTS == BANKTOOL_REQUEST_EURO_MAX * BANKTOOL_CENTS_PER_EURO, "the amount says 100000");
_Static_assert(BANKTOOL_RANGE_MAX_NIGHTS == 62, "the description and the range error say 62 nights");
_Static_assert(BANKTOOL_INVOICES_MAX == 16, "the description, the schema and the invoice error say 16");
_Static_assert(CARDPAY_NIGHT_SALES_MAX == BANKTOOL_PAYMENTS_OFFSET_MAX, "the offset of a night says 1024");
_Static_assert(BANKTOOL_NOT_SHOWN_RESERVE < BANKTOOL_TEXT_BUDGET, "the reserve leaves room for lines");

static const char card_description[] =
    "Compares, per bar night, the card money Viva received (finished card payments on the venue's own terminals, tips "
    "included) with the card payments on the fiscal receipts (the tip line included). Give date (YYYY-MM-DD, the night "
    "that starts that day; a night runs from noon to noon) for one night in detail: both totals, the difference, the "
    "payments matched one to one by amount and time, the Viva payments that have no receipt and, for them, the lines a "
    "person can ring up on the bar till. Give from_date and to_date (at most 62 nights) for one line per night; with "
    "no date the last 7 nights are listed. Tips are taken from the receipts' tip line; Viva's own tip figure is shown "
    "only when it is not zero. A night is final when both sides have been read past its end. Reads only: it never "
    "issues a receipt and never changes anything in Viva or on the till.";

static const char card_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"date\":{\"type\":\"string\",\"description\":\"One night in detail, YYYY-MM-DD (the day the night starts).\"},"
    "\"from_date\":{\"type\":\"string\",\"description\":\"First night of a list, YYYY-MM-DD.\"},"
    "\"to_date\":{\"type\":\"string\",\"description\":\"Last night of a list, YYYY-MM-DD; default from_date + 6 or "
    "today's night.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":1024,\"description\":\"With date: skip this many Viva "
    "payments without receipt (for long lists).\"}},"
    "\"additionalProperties\":false}";

static const char wallet_description[] =
    "Shows the Viva wallet as last read from Viva: each wallet's balance and available amount, and the saved "
    "beneficiaries (the bank accounts saved in the Viva app) with the beneficiary_id that request_payment takes, the "
    "friendly name, the beneficiary name and the IBAN. Archived beneficiaries are left out unless include_archived is "
    "true. The wallet's own transactions (fees, payouts, transfers) are shown when they can be read; today Viva has not "
    "issued the credentials for that, and the answer says so. Reads only; it never moves money.";

static const char wallet_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"include_archived\":{\"type\":\"boolean\",\"description\":\"Also list archived beneficiaries.\"},"
    "\"from_date\":{\"type\":\"string\",\"description\":\"First local day of wallet transactions, YYYY-MM-DD.\"},"
    "\"to_date\":{\"type\":\"string\",\"description\":\"Last local day of wallet transactions, YYYY-MM-DD; without "
    "dates the newest 50 are shown.\"}},"
    "\"additionalProperties\":false}";

static const char request_description[] =
    "Records a payment request for a person to pay in the Viva app; this system never sends money. Give the "
    "beneficiary as beneficiary_id (from get_wallet) or as iban, the amount (euro, at most two decimals, at most "
    "100000), the reason (the text to type as the transfer's reason in the app, at most 140 bytes: about 70 Cyrillic or "
    "140 Latin letters), due_date (YYYY-MM-DD, today or later, at most a year ahead) and, optionally, invoice_ids (at "
    "most 16) of the invoices this payment settles; each must be an unpaid invoice whose IBAN is the IBAN paid. Nothing "
    "is recorded when one is not. The answer shows exactly what to enter in the Viva app. A notification is raised when "
    "the request is still open after its due date. Once it is paid in the app, call mark_payment_paid. The change is "
    "immediate and lives only in this system.";

static const char request_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"beneficiary_id\":{\"type\":\"string\",\"description\":\"A saved beneficiary's id from get_wallet.\"},"
    "\"iban\":{\"type\":\"string\",\"description\":\"The IBAN to pay, when not choosing a saved beneficiary; spaces are "
    "ignored.\"},"
    "\"amount\":{\"type\":\"number\",\"minimum\":0.01,\"maximum\":100000,\"description\":\"Euro, at most two "
    "decimals.\"},"
    "\"reason\":{\"type\":\"string\",\"description\":\"The transfer's reason as it will be typed in the app; 1 to 140 "
    "bytes.\"},"
    "\"due_date\":{\"type\":\"string\",\"description\":\"YYYY-MM-DD, today or later.\"},"
    "\"invoice_ids\":{\"type\":\"array\",\"items\":{\"type\":\"integer\",\"minimum\":1},\"maxItems\":16,"
    "\"description\":\"Invoices this payment settles.\"}},"
    "\"required\":[\"amount\",\"reason\",\"due_date\"],\"additionalProperties\":false}";

static const char list_description[] =
    "Lists payment requests, newest first: id, state (open, OVERDUE when open after its due date, paid with the date, "
    "or cancelled), amount, beneficiary as saved in the Viva app, IBAN, due date, reason, and who asked for it and "
    "when. status chooses open (default), paid, cancelled or all. Give request_id to see one request with exactly what "
    "to enter in the Viva app. At most 50 per call; offset fetches the next ones. Reads only.";

static const char list_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"status\":{\"type\":\"string\",\"enum\":[\"open\",\"paid\",\"cancelled\",\"all\"],\"description\":\"open "
    "(default), paid, cancelled or all.\"},"
    "\"request_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2048,\"description\":\"One request in detail.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2048,\"description\":\"Requests to skip; the last line "
    "of a cut answer gives it.\"}},"
    "\"additionalProperties\":false}";

static const char mark_description[] =
    "Records that payment request request_id was paid in the Viva app, on paid_date (YYYY-MM-DD; default today; not in "
    "the future and at most a year back). Only an open request can be marked paid. The invoices it settles then count "
    "as paid. The change is immediate and lives only in this system; it does not check Viva.";

static const char mark_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"request_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2048,\"description\":\"The request that was "
    "paid.\"},"
    "\"paid_date\":{\"type\":\"string\",\"description\":\"YYYY-MM-DD, the day it was paid; default today.\"}},"
    "\"required\":[\"request_id\"],\"additionalProperties\":false}";

static const char cancel_description[] =
    "Cancels an open payment request that will not be paid. It stays listed as cancelled, and the invoices it was to "
    "settle count as unpaid again. A paid request cannot be cancelled. Nothing changes in Viva: if the transfer was "
    "already made in the app, mark the request paid instead. The change is immediate and cannot be undone; to pay "
    "later, request the payment again.";

static const char cancel_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"request_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2048,\"description\":\"The request to "
    "cancel.\"}},"
    "\"required\":[\"request_id\"],\"additionalProperties\":false}";

static const mcp_tool_t banktool_tools[] = {
    {{"get_card_income", 15}, {"Compare card income with receipts", 33},
     {card_description, sizeof card_description - 1u}, {card_schema, sizeof card_schema - 1u},
     banktool_get_card_income, MCP_TOOL_READ_ONLY},
    {{"get_wallet", 10}, {"Show the Viva wallet", 20}, {wallet_description, sizeof wallet_description - 1u},
     {wallet_schema, sizeof wallet_schema - 1u}, banktool_get_wallet, MCP_TOOL_READ_ONLY},
    {{"request_payment", 15}, {"Request a payment", 17}, {request_description, sizeof request_description - 1u},
     {request_schema, sizeof request_schema - 1u}, banktool_request_payment_tool, 0},
    {{"list_payment_requests", 21}, {"List payment requests", 21}, {list_description, sizeof list_description - 1u},
     {list_schema, sizeof list_schema - 1u}, banktool_list_payment_requests, MCP_TOOL_READ_ONLY},
    {{"mark_payment_paid", 17}, {"Mark a payment request paid", 27}, {mark_description, sizeof mark_description - 1u},
     {mark_schema, sizeof mark_schema - 1u}, banktool_mark_payment_paid, 0},
    {{"cancel_payment_request", 22}, {"Cancel a payment request", 24},
     {cancel_description, sizeof cancel_description - 1u}, {cancel_schema, sizeof cancel_schema - 1u},
     banktool_cancel_payment_request, MCP_TOOL_DESTRUCTIVE},
};

static uint8_t request_status(const void *slice, uint32_t request) {
    return (uint8_t)payreq_status(slice, request, NULL);
}

static bool slices_held(const banktool_run_t *run) {
    if (run->cardpay == NULL || run->wallet == NULL || run->payreq == NULL || run->texts == NULL) return false;
    return run->sales != NULL && run->people != NULL && run->invoices != NULL && run->ledger != NULL;
}

static bool open_run(void *ctx, banktool_run_t *run) {
    banktool_ctx_t *bound = ctx;
    const club_env_t *env;
    if (bound == NULL || bound->env.call == NULL) return false;
    env = &bound->env;
    run->ctx = bound;
    run->cardpay = club_slice(env, CARDPAY_SLICE);
    run->wallet = club_slice(env, WALLET_SLICE);
    run->payreq = club_slice(env, PAYREQ_SLICE);
    run->texts = club_slice(env, PAYREQ_TEXTS_SLICE);
    run->sales = club_slice(env, SALES_SLICE);
    run->people = club_slice(env, CLUB_SLICE_PEOPLE);
    run->invoices = club_slice(env, INVOICES_SLICE);
    run->ledger = club_slice(env, LEDGER_SLICE);
    run->now_utc = env->call->now_utc;
    run->today = eutime_local_day(run->now_utc, CLUB_UTC_OFFSET_S);
    run->tonight = eutime_night(run->now_utc, CLUB_UTC_OFFSET_S);
    bound->invoice_requests.ctx = run->payreq;
    bound->invoice_requests.status = request_status;
    return slices_held(run);
}

bool banktool_serve(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error, banktool_body_t body) {
    banktool_run_t run;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    memset(&run, 0, sizeof run);
    if (!open_run(ctx, &run)) {
        banktool_put_line(text, "the bank tools are not available.");
    } else {
        *is_error = !body(&run, args, text);
    }
    return !core_buf_overflow(text);
}

bool banktool_get_card_income(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return banktool_serve(ctx, args, text, is_error, banktool_card_income);
}

bool banktool_get_wallet(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return banktool_serve(ctx, args, text, is_error, banktool_wallet);
}

bool banktool_request_payment_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return banktool_serve(ctx, args, text, is_error, banktool_request_payment);
}

bool banktool_list_payment_requests(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return banktool_serve(ctx, args, text, is_error, banktool_list_requests);
}

bool banktool_mark_payment_paid(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return banktool_serve(ctx, args, text, is_error, banktool_mark_paid);
}

bool banktool_cancel_payment_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return banktool_serve(ctx, args, text, is_error, banktool_cancel_request);
}

static bool banktool_bind(void *ctx, const club_env_t *env) {
    banktool_ctx_t *bound = ctx;
    if (bound == NULL) return false;
    memset(bound, 0, sizeof *bound);
    if (env == NULL || env->call == NULL) return false;
    bound->env = *env;
    bound->invoice_requests.status = request_status;
    return true;
}

const club_toolset_t banktool_toolset = {
    "bank", banktool_tools, sizeof banktool_tools / sizeof banktool_tools[0], sizeof(banktool_ctx_t), banktool_bind,
};
