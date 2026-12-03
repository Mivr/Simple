#include "systems/money/bank/catalog/bank_catalog.h"

const declare_tool bank_rows[BANK_TOOLS] = {
    {.name = "get_card_income",
     .title = "Compare card income with receipts",
     .description = "Compares, per bar night, the card money Viva received (finished card payments on the venue's own terminals, tips included) with "
                 "the card payments on the fiscal receipts (the tip line included). Give date (YYYY-MM-DD, the night that starts that day; a night"
                 " runs from noon to noon) for one night in detail: both totals, the difference, the payments matched one to one by amount and tim"
                 "e, the Viva payments that have no receipt and, for them, the lines a person can ring up on the bar till. Give from_date and to_d"
                 "ate (at most 62 nights) for one line per night; with no date the last 7 nights are listed. Tips are taken from the receipts' tip"
                 " line; Viva's own tip figure is shown only when it is not zero. A night is final when both sides have been read past its end. Re"
                 "ads only: it never issues a receipt and never changes anything in Viva or on the till.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"One night in detail, YYYY-MM-DD (the day th"
                 "e night starts).\"},\"from_date\":{\"type\":\"string\",\"description\":\"First night of a list, YYYY-MM-DD.\"},\"to_date\":{\"ty"
                 "pe\":\"string\",\"description\":\"Last night of a list, YYYY-MM-DD; default from_date + 6 or today's night.\"},\"offset\":{\"typ"
                 "e\":\"integer\",\"minimum\":0,\"maximum\":1024,\"description\":\"With date: skip this many Viva payments without receipt (for lo"
                 "ng lists).\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_wallet",
     .title = "Show the Viva wallet",
     .description = "Shows the Viva wallet as last read from Viva: each wallet's balance and available amount, and the saved beneficiaries (the bank "
                 "accounts saved in the Viva app) with the beneficiary_id that request_payment takes, the friendly name, the beneficiary name and "
                 "the IBAN. Archived beneficiaries are left out unless include_archived is true. The wallet's own transactions (fees, payouts, tra"
                 "nsfers) are shown when they can be read; today Viva has not issued the credentials for that, and the answer says so. Reads only;"
                 " it never moves money.",
     .schema = "{\"type\":\"object\",\"properties\":{\"include_archived\":{\"type\":\"boolean\",\"description\":\"Also list archived beneficiari"
                 "es.\"},\"from_date\":{\"type\":\"string\",\"description\":\"First local day of wallet transactions, YYYY-MM-DD.\"},\"to_date\":{"
                 "\"type\":\"string\",\"description\":\"Last local day of wallet transactions, YYYY-MM-DD; without dates the newest 50 are shown."
                 "\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "request_payment",
     .title = "Request a payment",
     .description = "Records a payment request for a person to pay in the Viva app; this system never sends money. Give the beneficiary as beneficiar"
                 "y_id (from get_wallet) or as iban, the amount (euro, at most two decimals, at most 100000), the reason (the text to type as the "
                 "transfer's reason in the app, at most 140 bytes: about 70 Cyrillic or 140 Latin letters), due_date (YYYY-MM-DD, today or later, "
                 "at most a year ahead) and, optionally, invoice_ids (at most 16) of the invoices this payment settles; each must be an unpaid inv"
                 "oice whose IBAN is the IBAN paid. Nothing is recorded when one is not. The answer shows exactly what to enter in the Viva app. A"
                 " notification is raised when the request is still open after its due date. Once it is paid in the app, call mark_payment_paid. T"
                 "he change is immediate and lives only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"beneficiary_id\":{\"type\":\"string\",\"description\":\"A saved beneficiary's id from get"
                 "_wallet.\"},\"iban\":{\"type\":\"string\",\"description\":\"The IBAN to pay, when not choosing a saved beneficiary; spaces are i"
                 "gnored.\"},\"amount\":{\"type\":\"number\",\"minimum\":0.01,\"maximum\":100000,\"description\":\"Euro, at most two decimals.\"},"
                 "\"reason\":{\"type\":\"string\",\"description\":\"The transfer's reason as it will be typed in the app; 1 to 140 bytes.\"},\"due"
                 "_date\":{\"type\":\"string\",\"description\":\"YYYY-MM-DD, today or later.\"},\"invoice_ids\":{\"type\":\"array\",\"items\":{\"t"
                 "ype\":\"integer\",\"minimum\":1},\"maxItems\":16,\"description\":\"Invoices this payment settles.\"}},\"required\":[\"amount\","
                 "\"reason\",\"due_date\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "list_payment_requests",
     .title = "List payment requests",
     .description = "Lists payment requests, newest first: id, state (open, OVERDUE when open after its due date, paid with the date, or cancelled), "
                 "amount, beneficiary as saved in the Viva app, IBAN, due date, reason, and who asked for it and when. status chooses open (defaul"
                 "t), paid, cancelled or all. Give request_id to see one request with exactly what to enter in the Viva app. At most 50 per call; "
                 "offset fetches the next ones. Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"status\":{\"type\":\"string\",\"enum\":[\"open\",\"paid\",\"cancelled\",\"all\"],\"descri"
                 "ption\":\"open (default), paid, cancelled or all.\"},\"request_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2048,\"descr"
                 "iption\":\"One request in detail.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2048,\"description\":\"Requests "
                 "to skip; the last line of a cut answer gives it.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "mark_payment_paid",
     .title = "Mark a payment request paid",
     .description = "Records that payment request request_id was paid in the Viva app, on paid_date (YYYY-MM-DD; default today; not in the future and"
                 " at most a year back). Only an open request can be marked paid. The invoices it settles then count as paid. The change is immedi"
                 "ate and lives only in this system; it does not check Viva.",
     .schema = "{\"type\":\"object\",\"properties\":{\"request_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2048,\"description\":\"The r"
                 "equest that was paid.\"},\"paid_date\":{\"type\":\"string\",\"description\":\"YYYY-MM-DD, the day it was paid; default today.\"}"
                 "},\"required\":[\"request_id\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "cancel_payment_request",
     .title = "Cancel a payment request",
     .description = "Cancels an open payment request that will not be paid. It stays listed as cancelled, and the invoices it was to settle count as "
                 "unpaid again. A paid request cannot be cancelled. Nothing changes in Viva: if the transfer was already made in the app, mark the"
                 " request paid instead. The change is immediate and cannot be undone; to pay later, request the payment again.",
     .schema = "{\"type\":\"object\",\"properties\":{\"request_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2048,\"description\":\"The r"
                 "equest to cancel.\"}},\"required\":[\"request_id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
};

const declare_table bank_table = {
    .tools = bank_rows,
    .tool_count = BANK_TOOLS,
};
