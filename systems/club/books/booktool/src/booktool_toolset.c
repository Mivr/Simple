#include <string.h>

#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/books/booktool/src/booktool_internal.h"

_Static_assert(BANKBOOK_STATEMENTS_CAP == 1024, "the schemas and the statement_id error say 1024");
_Static_assert(BOOKTOOL_SUBMIT_LINES_MAX == 50, "the description, the schema and the lines error say 50");
_Static_assert(BANKBOOK_NAME_MAX == 140 && BANKBOOK_REFERENCE_MAX == 140, "the description says 140 bytes");
_Static_assert(BANKBOOK_RANGE_DAYS_MAX == BOOKTOOL_STATEMENT_RANGE_DAYS, "the range error says 400 days");
_Static_assert(BANKBOOK_AMOUNT_MAX_CENTS == (int64_t)BOOKTOOL_LINE_AMOUNT_UNITS * BOOKTOOL_CENTS_PER_UNIT,
               "the amount error says 1000000");
_Static_assert(BOOKTOOL_NOT_SHOWN_RESERVE < BOOKTOOL_TEXT_BUDGET, "the reserve leaves room for lines");

static const char accounts_description[] =
    "Lists the venue's bank and payment accounts with the days each opened and closed, and for each of the last "
    "three months (or the month given) whether its statements cover every active day, chain their balances, hold "
    "all their lines and have their file for the accountant. Shows the closing balance of the last statement. "
    "Reads only.";

static const char accounts_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descript"
    "ion\":\"A month as YYYY-MM. Default: the last three months (accounts), the previous month (lines, suggest); "
    "required by apply_suggestions.\"}},\"additionalProperties\":false}";

static const char set_account_description[] =
    "Adds a bank or payment account the venue holds or held, or changes one: give label (short, used in file "
    "names), kind (bank, payment_institution, acquirer_wallet or other), currency, iban and opened_date to add; "
    "give account and any of label, opened_date and closed_date to change. Set closed_date when the account is "
    "closed: its last statement must end that day with a balance of 0.00. Kind, currency and IBAN cannot change; "
    "an account opened again is added as a new one. The change is immediate and lives only in this system.";

static const char set_account_schema[] =
    "{\"type\":\"object\",\"properties\":{\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"descr"
    "iption\":\"An account's label or id, as accounts shows them.\"},\"label\":{\"type\":\"string\",\"minLength\":1"
    ",\"maxLength\":20,\"description\":\"1 to 20 lower-case letters, digits or '-', starting with a letter; used "
    "in file names of the package.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"bank\",\"payment_institution\",\"ac"
    "quirer_wallet\",\"other\"],\"description\":\"What the account is; only when "
    "adding.\"},\"currency\":{\"type\":\"string\",\"enum\":[\"EUR\",\"BGN\",\"USD\",\"GBP\",\"CHF\",\"RON\",\"PLN\""
    ",\"CZK\",\"HUF\",\"SEK\",\"DKK\",\"NOK\",\"TRY\"],\"description\":\"The account's currency; only when "
    "adding.\"},\"iban\":{\"type\":\"string\",\"maxLength\":42,\"description\":\"The account's IBAN, spaces "
    "allowed; only when adding, and only when it has one.\"},\"opened_date\":{\"type\":\"string\",\"minLength\":10,"
    "\"maxLength\":10,\"description\":\"YYYY-MM-DD: the first day the account was active; required when "
    "adding.\"},\"closed_date\":{\"type\":\"string\",\"maxLength\":10,\"description\":\"YYYY-MM-DD: the last day "
    "the account was active; \\\"\\\" when it is still open.\"}},\"additionalProperties\":false}";

static const char statement_description[] =
    "For the papers reader, or a person typing a short statement: records one statement of one account (from_date, "
    "to_date, opening and closing balance, the number of lines it holds after daily sums, and the md5 of the "
    "parsed file) and, optionally, file_id: the invoices file record of the statement document to give the "
    "accountant. Submit the lines with submit_lines. The same statement again changes nothing; for a held "
    "statement only file_id can be set. Refused for a closed month or days the account was not active.";

static const char statement_schema[] =
    "{\"type\":\"object\",\"properties\":{\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"descr"
    "iption\":\"An account's label or id, as accounts shows them.\"},\"statement_id\":{\"type\":\"integer\",\"minim"
    "um\":1,\"maximum\":1024,\"description\":\"A statement id, as submit_statement and accounts show "
    "it.\"},\"from_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: the "
    "first day of the statement, or of the range listed.\"},\"to_date\":{\"type\":\"string\",\"minLength\":10,\"max"
    "Length\":10,\"description\":\"YYYY-MM-DD: the last day of the statement, or of the range listed (at most 62 "
    "days).\"},\"opening\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000,\"description\":\"Open"
    "ing balance in the account's currency, at most two decimals.\"},\"closing\":{\"type\":\"number\",\"minimum\":-"
    "100000000,\"maximum\":100000000,\"description\":\"Closing balance in the account's currency, at most two "
    "decimals.\"},\"line_count\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"Lines the "
    "statement holds after the reader's nightly sums.\"},\"md5\":{\"type\":\"string\",\"minLength\":32,\"maxLength"
    "\":32,\"description\":\"32 hex digits of the parsed source file; omit when "
    "typed.\"},\"file_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description\":\"The invoices "
    "file record of the statement document to give the accountant.\"},\"entered\":{\"type\":\"string\",\"enum\":[\""
    "file\",\"typed\"],\"description\":\"file (parsed from an export; default with md5) or typed by a person "
    "(default without md5).\"},\"source_file_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"descriptio"
    "n\":\"The invoices file record of the parsed source file when it is not file_id (for example the transaction "
    "export behind a PDF statement).\"}},\"required\":[\"account\"],\"additionalProperties\":false}";

static const char lines_description[] =
    "For the papers reader: records up to 50 lines of a statement recorded with submit_statement. Each line gives "
    "booked_date, amount (signed, in the account's currency: money in positive, out negative), bank_ref (the "
    "bank's id of the row; for rows without one, the reader's derived id), seq (its position in the statement), "
    "and optionally value_date, balance_after, kind, subtype, rows and night (for a nightly sum of card credits or "
    "their fees), name, reference and party_account. A line already held with the same content changes nothing; "
    "with other content it is refused, and the others are still recorded. Texts longer than 140 bytes are cut. The "
    "answer lists what was recorded and refused, and whether the statement is now complete.";

static const char lines_schema[] =
    "{\"type\":\"object\",\"properties\":{\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"descr"
    "iption\":\"An account's label or id, as accounts shows them.\"},\"statement_id\":{\"type\":\"integer\",\"minim"
    "um\":1,\"maximum\":1024,\"description\":\"A statement id, as submit_statement and accounts show "
    "it.\"},\"lines\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":50,\"description\":\"The lines, each with "
    "booked_date, amount, bank_ref and seq.\",\"items\":{\"type\":\"object\",\"properties\":{\"booked_date\":{\"typ"
    "e\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: the day the bank booked "
    "it.\"},\"amount\":{\"type\":\"number\",\"minimum\":-1000000,\"maximum\":1000000,\"description\":\"Signed, in "
    "the account's currency: money in positive, out negative; not "
    "0.\"},\"bank_ref\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":36,\"description\":\"The bank's id of "
    "the row (UUID, 32 hex digits or a decimal id), or the reader's derived "
    "id.\"},\"seq\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535,\"description\":\"Position of the line "
    "in its statement, from 1.\"},\"value_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"descripti"
    "on\":\"YYYY-MM-DD, when it differs from booked_date (at most 7 days "
    "apart).\"},\"balance_after\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000,\"description\""
    ":\"Balance after the line, when the source gives it.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"unknown\",\""
    "card_settlement\",\"fee\",\"transfer_in\",\"transfer_out\",\"own_transfer\",\"payout\",\"cash_deposit\",\"cash"
    "_withdrawal\",\"card_payment\",\"tax\",\"salary\",\"interest\",\"refund\",\"other\"],\"description\":\"The "
    "reader's guess of what the line is; default unknown.\"},\"subtype\":{\"type\":\"integer\",\"minimum\":0,\"maxi"
    "mum\":65535,\"description\":\"The source's own row type; default "
    "0.\"},\"rows\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535,\"description\":\"Source rows summed "
    "into this line; default 1.\"},\"night\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\""
    ":\"YYYY-MM-DD: the bar night of a nightly sum of card credits or their fees; required when rows is above "
    "1.\"},\"name\":{\"type\":\"string\",\"description\":\"The other party's name; cut at 140 "
    "bytes.\"},\"reference\":{\"type\":\"string\",\"description\":\"The payment reference or description; cut at "
    "140 bytes.\"},\"party_account\":{\"type\":\"string\",\"maxLength\":42,\"description\":\"The other party's "
    "IBAN or account number; spaces are removed.\"}},\"required\":[\"booked_date\",\"amount\",\"bank_ref\",\"seq\"]"
    ",\"additionalProperties\":false}}},\"required\":[\"statement_id\",\"lines\"],\"additionalProperties\":false}";

static const char list_lines_description[] =
    "Lists the bank lines of a month (or a date range of at most 62 days) with how each is matched, or, with source c"
    "ash, the cash ledger entries taken out or put in with how each is explained. Filter by account and by status: un"
    "matched (default), matched or all. Ids are what match takes. Totals first: lines, money in and out, and what is "
    "still unmatched. Reads only.";

static const char list_lines_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descriptio"
    "n\":\"A month as YYYY-MM. Default: the last three months (accounts), the previous month (lines, suggest); requir"
    "ed by apply_suggestions.\"},\"from_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\""
    ":\"YYYY-MM-DD: the first day of the statement, or of the range listed.\"},\"to_date\":{\"type\":\"string\",\"min"
    "Length\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: the last day of the statement, or of the range listed"
    " (at most 62 days).\"},\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"description\":\"An ac"
    "count's label or id, as accounts shows them.\"},\"source\":{\"type\":\"string\",\"enum\":[\"bank\",\"cash\"],\"d"
    "escription\":\"bank lines (default) or cash ledger entries.\"},\"status\":{\"type\":\"string\",\"enum\":[\"unmat"
    "ched\",\"matched\",\"all\"],\"description\":\"unmatched (default), matched or all.\"},\"offset\":{\"type\":\"int"
    "eger\",\"minimum\":0,\"maximum\":16384,\"description\":\"Lines or items to skip; the last line of a cut answer g"
    "ives it.\"}},\"additionalProperties\":false}";

static const char match_description[] =
    "Explains money: give bank line ids and/or cash entry ids, and what explains them: invoice ids, payment request i"
    "ds and/or one reason (fee, card_income, salary, owner, own_transfer, refund, undocumented with class shift_pay, "
    "purchase or other, or other with a note; contributions, vat, other_tax, count_difference). Amounts are euro and "
    "default to what is still open on each item; give amounts to split (a partial payment). The match must balance: m"
    "oney in equals what explains it, to the cent; an own transfer is two bank lines of opposite sign, or one line wi"
    "th reason own_transfer while the other side is still in transit. With each true, every listed money item gets it"
    "s own match with the same reason. When an invoice is fully paid by its matches, it is linked to the cash entry, "
    "or as paid by bank, if it has no payment link yet; a completed match marks a payment request paid. Refused for c"
    "losed months. The change is immediate and lives only in this system; dissolve a wrong match with unmatch.";

static const char match_schema[] =
    "{\"type\":\"object\",\"properties\":{\"line_ids\":{\"type\":\"array\",\"maxItems\":16,\"items\":{\"type\":\"inte"
    "ger\",\"minimum\":1,\"maximum\":16384},\"description\":\"Bank line ids from lines.\"},\"cash_ids\":{\"type\":\"a"
    "rray\",\"maxItems\":16,\"items\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":6144},\"description\":\"Cash en"
    "try ids from lines with source cash.\"},\"invoice_ids\":{\"type\":\"array\",\"maxItems\":16,\"items\":{\"type\":"
    "\"integer\",\"minimum\":1,\"maximum\":8192},\"description\":\"Invoice ids that explain the money.\"},\"request_i"
    "ds\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2048},\"descri"
    "ption\":\"Payment request ids; their invoices are added.\"},\"amounts\":{\"type\":\"object\",\"additionalPropert"
    "ies\":{\"type\":\"number\",\"minimum\":0.01,\"maximum\":1000000},\"description\":\"Optional euro allocations by "
    "key line:<id>, cash:<id>, invoice:<id>, request:<id> or reason; positive, at most two decimals.\"},\"reason\":{"
    "\"type\":\"string\",\"enum\":[\"fee\",\"card_income\",\"salary\",\"contributions\",\"owner\",\"own_transfer\",\""
    "refund\",\"undocumented\",\"other\",\"vat\",\"other_tax\",\"count_difference\"],\"description\":\"A reason that "
    "explains the money, alone or with documents.\"},\"class\":{\"type\":\"string\",\"enum\":[\"shift_pay\",\"purchas"
    "e\",\"other\"],\"description\":\"With reason undocumented: what the money paid.\"},\"night\":{\"type\":\"string"
    "\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: the bar night, with card_income or shift_pay."
    "\"},\"payee\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id (the number after #) or email; with"
    " shift_pay (required) or salary.\"},\"note\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":160,\"descriptio"
    "n\":\"1 to 160 bytes without line breaks; required with reason other.\"},\"each\":{\"type\":\"boolean\",\"descri"
    "ption\":\"true: one match per money item, each with the reason given.\"}},\"additionalProperties\":false}";

static const char suggest_description[] =
    "Proposes how to match the unmatched money of a month: for each bank line or cash entry taken out, the candidates"
    " with why (same IBAN and amount as an unpaid invoice or a payment request, invoices of that IBAN that add up to "
    "the amount, the other side of a transfer between own accounts, a cash deposit, a fee row, a day of card settleme"
    "nts), and whether the candidate is certain. Certain ones can be applied together with apply_suggestions. Reads o"
    "nly.";

static const char suggest_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descriptio"
    "n\":\"A month as YYYY-MM. Default: the last three months (accounts), the previous month (lines, suggest); requir"
    "ed by apply_suggestions.\"},\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"description\":\""
    "An account's label or id, as accounts shows them.\"},\"source\":{\"type\":\"string\",\"enum\":[\"bank\",\"cash\""
    "],\"description\":\"bank lines (default) or cash ledger entries.\"},\"offset\":{\"type\":\"integer\",\"minimum\""
    ":0,\"maximum\":16384,\"description\":\"Lines or items to skip; the last line of a cut answer gives it.\"}},\"add"
    "itionalProperties\":false}";

static const char apply_description[] =
    "Applies, for one month, every suggestion that suggest marks certain (transfers between own accounts, cash deposi"
    "ts, fee rows, card settlement nights, a single matching payment request, cash entries already linked to invoices"
    ", cash count corrections), as if match had been called for each. Refused for a closed month. Answers how many ma"
    "tches were made and lists what is still unmatched. The change is immediate; dissolve a wrong match with unmatch.";

static const char apply_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descriptio"
    "n\":\"A month as YYYY-MM. Default: the last three months (accounts), the previous month (lines, suggest); requir"
    "ed by apply_suggestions.\"},\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"description\":\""
    "An account's label or id, as accounts shows them.\"}},\"required\":[\"month\"],\"additionalProperties\":false}";

static const char unmatch_description[] =
    "Dissolves a match that was wrong: its money and documents count as unmatched again; the match stays listed as di"
    "ssolved with the reason. Payment links made in step with it (an invoice marked paid by bank or linked to the cas"
    "h entry) are removed when they still point to it; a payment request marked paid stays paid. Refused for a closed"
    " month. The change is immediate and cannot be undone; match again instead.";

static const char unmatch_schema[] =
    "{\"type\":\"object\",\"properties\":{\"match_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16384,\"descri"
    "ption\":\"The match to dissolve, as match and lines show it.\"},\"why\":{\"type\":\"string\",\"minLength\":1,\"m"
    "axLength\":160,\"description\":\"Why the match was wrong: 1 to 160 bytes without line breaks.\"}},\"required\":["
    "\"match_id\",\"why\"],\"additionalProperties\":false}";

static const char void_description[] =
    "Takes a duplicated or wrongly imported bank line, or a whole statement with its lines, out of the books: give li"
    "ne_id or statement_id and void_reason (duplicate, wrong_import or other). It stays listed as voided and counts n"
    "owhere (coverage, sums, matching). Refused for a line in a live match (dissolve it with unmatch first) and for a"
    " closed month. The change is immediate and cannot be undone; submit the line again with a new bank_ref if needed"
    ".";

static const char void_schema[] =
    "{\"type\":\"object\",\"properties\":{\"line_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16384,\"descrip"
    "tion\":\"The bank line to take out.\"},\"statement_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":1024,\"d"
    "escription\":\"A statement id, as submit_statement and accounts show it.\"},\"void_reason\":{\"type\":\"string\""
    ",\"enum\":[\"duplicate\",\"wrong_import\",\"other\"],\"description\":\"duplicate, wrong_import or other.\"}},\"r"
    "equired\":[\"void_reason\"],\"additionalProperties\":false}";

static const mcp_tool_t booktool_tools[] = {
    {{"list_bank_accounts", 18}, {"List bank accounts", 18}, {accounts_description, sizeof accounts_description - 1u},
     {accounts_schema, sizeof accounts_schema - 1u}, booktool_accounts_tool, MCP_TOOL_READ_ONLY},
    {{"set_bank_account", 16}, {"Add or change a bank account", 28},
     {set_account_description, sizeof set_account_description - 1u},
     {set_account_schema, sizeof set_account_schema - 1u}, booktool_set_account_tool, 0},
    {{"submit_bank_statement", 21}, {"Submit a bank statement", 23},
     {statement_description, sizeof statement_description - 1u}, {statement_schema, sizeof statement_schema - 1u},
     booktool_submit_statement_tool, MCP_TOOL_IDEMPOTENT},
    {{"submit_bank_lines", 17}, {"Submit bank statement lines", 27}, {lines_description, sizeof lines_description - 1u},
     {lines_schema, sizeof lines_schema - 1u}, booktool_submit_lines_tool, MCP_TOOL_IDEMPOTENT},
    {{"list_bank_lines", 15}, {"List bank lines or cash entries", 31},
     {list_lines_description, sizeof list_lines_description - 1u}, {list_lines_schema, sizeof list_lines_schema - 1u},
     booktool_lines_tool, MCP_TOOL_READ_ONLY},
    {{"suggest_matches", 15}, {"Suggest matches", 15}, {suggest_description, sizeof suggest_description - 1u},
     {suggest_schema, sizeof suggest_schema - 1u}, booktool_suggest_tool, MCP_TOOL_READ_ONLY},
    {{"apply_certain_matches", 21}, {"Apply certain suggestions", 25},
     {apply_description, sizeof apply_description - 1u}, {apply_schema, sizeof apply_schema - 1u},
     booktool_apply_tool, 0},
    {{"match_money", 11}, {"Match money to documents", 24}, {match_description, sizeof match_description - 1u},
     {match_schema, sizeof match_schema - 1u}, booktool_match_tool, 0},
    {{"dissolve_match", 14}, {"Dissolve a match", 16}, {unmatch_description, sizeof unmatch_description - 1u},
     {unmatch_schema, sizeof unmatch_schema - 1u}, booktool_unmatch_tool, MCP_TOOL_DESTRUCTIVE},
    {{"void_bank_entry", 15}, {"Take a bank line or statement out of the books", 46},
     {void_description, sizeof void_description - 1u}, {void_schema, sizeof void_schema - 1u}, booktool_void_tool,
     MCP_TOOL_DESTRUCTIVE},
};

static uint8_t request_status(const void *slice, uint32_t request) {
    return (uint8_t)payreq_status(slice, request, NULL);
}

static bool booktool_bind(void *ctx, const club_env_t *env) {
    booktool_ctx_t *bound = ctx;
    if (bound == NULL) return false;
    memset(bound, 0, sizeof *bound);
    if (env == NULL || env->call == NULL) return false;
    bound->env = *env;
    bound->invoice_requests.status = request_status;
    return true;
}

const club_toolset_t booktool_toolset = {
    "books", booktool_tools, sizeof booktool_tools / sizeof booktool_tools[0], sizeof(booktool_ctx_t), booktool_bind,
};
