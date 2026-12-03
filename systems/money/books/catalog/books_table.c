#include "systems/money/books/catalog/books_catalog.h"

const declare_tool books_rows[BOOKS_TOOLS] = {
    {.name = "list_bank_accounts",
     .title = "List bank accounts",
     .description = "Lists the venue's bank and payment accounts with the days each opened and closed, and for each o"
                 "f the last three months (or the month given) whether its statements cover every active day, chai"
                 "n their balances, hold all their lines and have their file for the accountant. Shows the closing"
                 " balance of the last statement. Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: last three months (accounts), previous month (lines, suggest).\"}},\"addition"
                 "alProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_bank_account",
     .title = "Add or change a bank account",
     .description = "Adds a bank or payment account the venue holds or held, or changes one: give label (short, used "
                 "in file names), kind (bank, payment_institution, acquirer_wallet or other), currency, iban and o"
                 "pened_date to add; give account and any of label, opened_date and closed_date to change. Set clo"
                 "sed_date when the account is closed: its last statement must end that day with a balance of 0.00"
                 ". Kind, currency and IBAN cannot change; an account opened again is added as a new one. The chan"
                 "ge is immediate and lives only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"descript"
                 "ion\":\"Label or id from accounts.\"},\"label\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"descri"
                 "ption\":\"a-z, 0-9 or '-', starting with a letter; used in package file names.\"},\"kind\":{\"type\":\"s"
                 "tring\",\"enum\":[\"bank\",\"payment_institution\",\"acquirer_wallet\",\"other\"],\"description\":\"Only when "
                 "adding.\"},\"currency\":{\"type\":\"string\",\"enum\":[\"EUR\",\"BGN\",\"USD\",\"GBP\",\"CHF\",\"RON\",\"PLN\",\"CZK\",\"H"
                 "UF\",\"SEK\",\"DKK\",\"NOK\",\"TRY\"],\"description\":\"Only when adding.\"},\"iban\":{\"type\":\"string\",\"maxLeng"
                 "th\":42,\"description\":\"Spaces allowed; only when adding.\"},\"opened_date\":{\"type\":\"string\",\"minLen"
                 "gth\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: first active day; required when adding.\"},\"clo"
                 "sed_date\":{\"type\":\"string\",\"maxLength\":10,\"description\":\"YYYY-MM-DD: last active day; \\\"\\\" while"
                 " open.\"}},\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "submit_bank_statement",
     .title = "Submit a bank statement",
     .description = "For the papers reader, or a person typing a short statement: records one statement of one accoun"
                 "t (from_date, to_date, opening and closing balance, the number of lines it holds after daily sum"
                 "s, and the md5 of the parsed file) and, optionally, file_id: the invoices file record of the sta"
                 "tement document to give the accountant. Submit the lines with submit_lines. The same statement a"
                 "gain changes nothing; for a held statement only file_id can be set. Refused for a closed month o"
                 "r days the account was not active.",
     .schema = "{\"type\":\"object\",\"properties\":{\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"descript"
                 "ion\":\"Label or id from accounts.\"},\"statement_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":1024,\""
                 "description\":\"From submit_statement or accounts.\"},\"from_date\":{\"type\":\"string\",\"minLength\":10,\""
                 "maxLength\":10,\"description\":\"YYYY-MM-DD: first day of the statement or range.\"},\"to_date\":{\"type"
                 "\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: last day of the statement or"
                 " range (range at most 62 days).\"},\"opening\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":1000"
                 "00000,\"description\":\"Account currency, two decimals.\"},\"closing\":{\"type\":\"number\",\"minimum\":-100"
                 "000000,\"maximum\":100000000,\"description\":\"Account currency, two decimals.\"},\"line_count\":{\"type\""
                 ":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"After the reader's nightly sums.\"},\"md5\":{\""
                 "type\":\"string\",\"minLength\":32,\"maxLength\":32,\"description\":\"Of the parsed file; omit when typed."
                 "\"},\"file_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8192,\"description\":\"Invoices file record of"
                 " the statement document.\"},\"entered\":{\"type\":\"string\",\"enum\":[\"file\",\"typed\"],\"description\":\"Def"
                 "ault file with md5, typed without.\"},\"source_file_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":81"
                 "92,\"description\":\"Invoices file record of the parsed source, if not file_id.\"}},\"required\":[\"acc"
                 "ount\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "submit_bank_lines",
     .title = "Submit bank statement lines",
     .description = "For the papers reader: records up to 50 lines of a statement recorded with submit_statement. Eac"
                 "h line gives booked_date, amount (signed, in the account's currency: money in positive, out nega"
                 "tive), bank_ref (the bank's id of the row; for rows without one, the reader's derived id), seq ("
                 "its position in the statement), and optionally value_date, balance_after, kind, subtype, rows an"
                 "d night (for a nightly sum of card credits or their fees), name, reference and party_account. A "
                 "line already held with the same content changes nothing; with other content it is refused, and t"
                 "he others are still recorded. Texts longer than 140 bytes are cut. The answer lists what was rec"
                 "orded and refused, and whether the statement is now complete.",
     .schema = "{\"type\":\"object\",\"properties\":{\"account\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"descript"
                 "ion\":\"Label or id from accounts.\"},\"statement_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":1024,\""
                 "description\":\"From submit_statement or accounts.\"},\"lines\":{\"type\":\"array\",\"minItems\":1,\"maxItem"
                 "s\":50,\"items\":{\"type\":\"object\",\"properties\":{\"booked_date\":{\"type\":\"string\",\"minLength\":10,\"maxL"
                 "ength\":10,\"description\":\"YYYY-MM-DD.\"},\"amount\":{\"type\":\"number\",\"minimum\":-1000000,\"maximum\":10"
                 "00000,\"description\":\"Account currency, in positive, out negative; not 0.\"},\"bank_ref\":{\"type\":\"s"
                 "tring\",\"minLength\":1,\"maxLength\":36,\"description\":\"The bank's row id, or the reader's own.\"},\"se"
                 "q\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535,\"description\":\"Position in the statement, from "
                 "1.\"},\"value_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD if no"
                 "t booked_date; at most 7 days apart.\"},\"balance_after\":{\"type\":\"number\",\"minimum\":-100000000,\"ma"
                 "ximum\":100000000},\"kind\":{\"type\":\"string\",\"enum\":[\"unknown\",\"card_settlement\",\"fee\",\"transfer_in"
                 "\",\"transfer_out\",\"own_transfer\",\"payout\",\"cash_deposit\",\"cash_withdrawal\",\"card_payment\",\"tax\",\""
                 "salary\",\"interest\",\"refund\",\"other\"]},\"subtype\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":65535},\""
                 "rows\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535,\"description\":\"Source rows summed; default 1"
                 ".\"},\"night\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD bar night; "
                 "required when rows is above 1.\"},\"name\":{\"type\":\"string\"},\"reference\":{\"type\":\"string\"},\"party_a"
                 "ccount\":{\"type\":\"string\",\"maxLength\":42}},\"required\":[\"booked_date\",\"amount\",\"bank_ref\",\"seq\"],\""
                 "additionalProperties\":false}}},\"required\":[\"statement_id\",\"lines\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_bank_lines",
     .title = "List bank lines or cash entries",
     .description = "Lists the bank lines of a month (or a date range of at most 62 days) with how each is matched, o"
                 "r, with source cash, the cash ledger entries taken out or put in with how each is explained. Fil"
                 "ter by account and by status: unmatched (default), matched or all. Ids are what match takes. Tot"
                 "als first: lines, money in and out, and what is still unmatched. Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: last three months (accounts), previous month (lines, suggest).\"},\"from_date"
                 "\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: first day of the sta"
                 "tement or range.\"},\"to_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-"
                 "MM-DD: last day of the statement or range (range at most 62 days).\"},\"account\":{\"type\":\"string\","
                 "\"minLength\":1,\"maxLength\":20,\"description\":\"Label or id from accounts.\"},\"source\":{\"type\":\"strin"
                 "g\",\"enum\":[\"bank\",\"cash\"],\"description\":\"Default bank.\"},\"status\":{\"type\":\"string\",\"enum\":[\"unma"
                 "tched\",\"matched\",\"all\"],\"description\":\"Default unmatched.\"},\"offset\":{\"type\":\"integer\",\"minimum\""
                 ":0,\"maximum\":16384,\"description\":\"From a cut answer's last line.\"}},\"additionalProperties\":false"
                 "}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "suggest_matches",
     .title = "Suggest matches",
     .description = "Proposes how to match the unmatched money of a month: for each bank line or cash entry taken out"
                 ", the candidates with why (same IBAN and amount as an unpaid invoice or a payment request, invoi"
                 "ces of that IBAN that add up to the amount, the other side of a transfer between own accounts, a"
                 " cash deposit, a fee row, a day of card settlements), and whether the candidate is certain. Cert"
                 "ain ones can be applied together with apply_suggestions. Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: last three months (accounts), previous month (lines, suggest).\"},\"account\":"
                 "{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"description\":\"Label or id from accounts.\"},\"sourc"
                 "e\":{\"type\":\"string\",\"enum\":[\"bank\",\"cash\"],\"description\":\"Default bank.\"},\"offset\":{\"type\":\"inte"
                 "ger\",\"minimum\":0,\"maximum\":16384,\"description\":\"From a cut answer's last line.\"}},\"additionalPro"
                 "perties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "apply_certain_matches",
     .title = "Apply certain suggestions",
     .description = "Applies, for one month, every suggestion that suggest marks certain (transfers between own accou"
                 "nts, cash deposits, fee rows, card settlement nights, a single matching payment request, cash en"
                 "tries already linked to invoices, cash count corrections), as if match had been called for each."
                 " Refused for a closed month. Answers how many matches were made and lists what is still unmatche"
                 "d. The change is immediate; dissolve a wrong match with unmatch.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: last three months (accounts), previous month (lines, suggest).\"},\"account\":"
                 "{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"description\":\"Label or id from accounts.\"}},\"requ"
                 "ired\":[\"month\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "match_money",
     .title = "Match money to documents",
     .description = "Explains money: give bank line ids and/or cash entry ids, and what explains them: invoice ids, p"
                 "ayment request ids and/or one reason (fee, card_income, salary, owner, own_transfer, refund, und"
                 "ocumented with class shift_pay, purchase or other, or other with a note; contributions, vat, oth"
                 "er_tax, count_difference). Amounts are euro and default to what is still open on each item; give"
                 " amounts to split (a partial payment). The match must balance: money in equals what explains it,"
                 " to the cent; an own transfer is two bank lines of opposite sign, or one line with reason own_tr"
                 "ansfer while the other side is still in transit. With each true, every listed money item gets it"
                 "s own match with the same reason. When an invoice is fully paid by its matches, it is linked to "
                 "the cash entry, or as paid by bank, if it has no payment link yet; a completed match marks a pay"
                 "ment request paid. Refused for closed months. The change is immediate and lives only in this sys"
                 "tem; dissolve a wrong match with unmatch.",
     .schema = "{\"type\":\"object\",\"properties\":{\"line_ids\":{\"type\":\"array\",\"maxItems\":16,\"items\":{\"type\":\"integer"
                 "\",\"minimum\":1,\"maximum\":16384},\"description\":\"From lines.\"},\"cash_ids\":{\"type\":\"array\",\"maxItems"
                 "\":16,\"items\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":6144},\"description\":\"From lines with source"
                 " cash.\"},\"invoice_ids\":{\"type\":\"array\",\"maxItems\":16,\"items\":{\"type\":\"integer\",\"minimum\":1,\"maxi"
                 "mum\":8192}},\"request_ids\":{\"type\":\"array\",\"maxItems\":4,\"items\":{\"type\":\"integer\",\"minimum\":1,\"ma"
                 "ximum\":2048},\"description\":\"Adds their invoices.\"},\"amounts\":{\"type\":\"object\",\"additionalPropert"
                 "ies\":{\"type\":\"number\",\"minimum\":0.01,\"maximum\":1000000},\"description\":\"Euro by key line:<id>, ca"
                 "sh:<id>, invoice:<id>, request:<id> or reason.\"},\"reason\":{\"type\":\"string\",\"enum\":[\"fee\",\"card_i"
                 "ncome\",\"salary\",\"contributions\",\"owner\",\"own_transfer\",\"refund\",\"undocumented\",\"other\",\"vat\",\"ot"
                 "her_tax\",\"count_difference\"],\"description\":\"Alone or with documents.\"},\"class\":{\"type\":\"string\","
                 "\"enum\":[\"shift_pay\",\"purchase\",\"other\"],\"description\":\"With reason undocumented.\"},\"night\":{\"typ"
                 "e\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD bar night, with card_income "
                 "or shift_pay.\"},\"payee\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id or email; with shi"
                 "ft_pay (required) or salary.\"},\"note\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":160,\"descriptio"
                 "n\":\"Required with reason other; no line breaks.\"},\"each\":{\"type\":\"boolean\",\"description\":\"One ma"
                 "tch per money item.\"}},\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "dissolve_match",
     .title = "Dissolve a match",
     .description = "Dissolves a match that was wrong: its money and documents count as unmatched again; the match st"
                 "ays listed as dissolved with the reason. Payment links made in step with it (an invoice marked p"
                 "aid by bank or linked to the cash entry) are removed when they still point to it; a payment requ"
                 "est marked paid stays paid. Refused for a closed month. The change is immediate and cannot be un"
                 "done; match again instead.",
     .schema = "{\"type\":\"object\",\"properties\":{\"match_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16384,\"descrip"
                 "tion\":\"From match or lines.\"},\"why\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":160,\"description\""
                 ":\"No line breaks.\"}},\"required\":[\"match_id\",\"why\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "void_bank_entry",
     .title = "Take a bank line or statement out of the books",
     .description = "Takes a duplicated or wrongly imported bank line, or a whole statement with its lines, out of th"
                 "e books: give line_id or statement_id and void_reason (duplicate, wrong_import or other). It sta"
                 "ys listed as voided and counts nowhere (coverage, sums, matching). Refused for a line in a live "
                 "match (dissolve it with unmatch first) and for a closed month. The change is immediate and canno"
                 "t be undone; submit the line again with a new bank_ref if needed.",
     .schema = "{\"type\":\"object\",\"properties\":{\"line_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16384,\"descript"
                 "ion\":\"From lines.\"},\"statement_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":1024,\"description\":\"F"
                 "rom submit_statement or accounts.\"},\"void_reason\":{\"type\":\"string\",\"enum\":[\"duplicate\",\"wrong_im"
                 "port\",\"other\"]}},\"required\":[\"void_reason\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "get_month_status",
     .title = "Show the month-end checklist",
     .description = "Shows the month-end checklist of one month (default: the previous month): each step (statements,"
                 " fiscal reports, invoices read, bank lines matched, cash, shifts, paper invoices scanned, undocu"
                 "mented expenses reviewed, package sent) with done, waived, open or not yet due, the first gaps w"
                 "ith the ids to act on and the tool to use, the target day of each step, and whether the month ca"
                 "n be closed now. A closed month also shows who closed it and whether its figures changed since. "
                 "Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: previous month (devices: last three).\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "confirm_month_item",
     .title = "Confirm or waive a month-end step",
     .description = "Records a person's word on one step of a month: confirm paper_invoices_scanned, undocumented_rev"
                 "iewed or package_sent (the last only after closing); waive a computed step (statements, fiscal, "
                 "invoices, bank_matched, cash, shifts) with a note of at most 48 bytes, for the whole step or, fo"
                 "r statements and fiscal, one account or device (and for a device, one report kind); or withdraw "
                 "an earlier confirmation or waiver (mark withdraw). Refused for a closed month except package_sen"
                 "t. The change is immediate and lives only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: previous month (devices: last three).\"},\"item\":{\"type\":\"string\",\"enum\":[\"st"
                 "atements\",\"fiscal\",\"invoices\",\"bank_matched\",\"cash\",\"shifts\",\"paper_invoices_scanned\",\"undocumen"
                 "ted_reviewed\",\"package_sent\"]},\"mark\":{\"type\":\"string\",\"enum\":[\"confirm\",\"waive\",\"withdraw\"],\"de"
                 "scription\":\"Default confirm (manual steps); waive a computed step.\"},\"account\":{\"type\":\"string\","
                 "\"minLength\":1,\"maxLength\":20,\"description\":\"With item statements: one account from books account"
                 "s.\"},\"device\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"description\":\"Label or id from devi"
                 "ces.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"payments\",\"vat\"],\"description\":\"payments by payment type"
                 ", vat by VAT group.\"},\"note\":{\"type\":\"string\",\"maxLength\":48,\"description\":\"Required to waive.\"}"
                 "},\"required\":[\"item\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_fiscal_devices",
     .title = "List fiscal devices",
     .description = "Lists the fiscal devices (cash registers) with their vendor, the register each serves (door, bar"
                 ", other), whether this system mirrors their receipts (pos, with the POS register number) or not "
                 "(none), serial and fiscal memory number, the days each was in use, and for the last three months"
                 " which of its two monthly reports are held and from where (printed, or summed from its Z reports"
                 "). Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: previous month (devices: last three).\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_fiscal_device",
     .title = "Add or change a fiscal device",
     .description = "Adds a fiscal device or changes one: give label, vendor (datecs, daisy or other), register (door"
                 ", bar or other), mirror (pos when its receipts reach this system through the POS, with pos_regis"
                 "ter; none otherwise), serial, fiscal_memory and from_date to add; give device and any of label, "
                 "pos_register, from_date and to_date to change. Serial, fiscal memory number, vendor, mirror and "
                 "register cannot change: a replaced or moved device is added as a new record from the first of a "
                 "month, with to_date set on the old one. The change is immediate and lives only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"device\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"descripti"
                 "on\":\"Label or id from devices.\"},\"label\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"descript"
                 "ion\":\"a-z, 0-9 or '-', starting with a letter; used in package file names.\"},\"vendor\":{\"type\":\"s"
                 "tring\",\"enum\":[\"datecs\",\"daisy\",\"other\"],\"description\":\"Only when adding.\"},\"register\":{\"type\":\""
                 "string\",\"enum\":[\"door\",\"bar\",\"other\"],\"description\":\"Only when adding.\"},\"mirror\":{\"type\":\"strin"
                 "g\",\"enum\":[\"pos\",\"none\"],\"description\":\"pos if its receipts come through the POS; only when addi"
                 "ng.\"},\"pos_register\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":65535,\"description\":\"Required with "
                 "mirror pos.\"},\"serial\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"description\":\"Letters and "
                 "digits; only when adding.\"},\"fiscal_memory\":{\"type\":\"string\",\"maxLength\":16,\"description\":\"Lette"
                 "rs and digits; only when adding.\"},\"from_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"d"
                 "escription\":\"YYYY-MM-DD: first day in use; required when adding.\"},\"to_date\":{\"type\":\"string\",\"m"
                 "axLength\":10,\"description\":\"YYYY-MM-DD: last day in use; \\\"\\\" while in use.\"}},\"additionalProper"
                 "ties\":false}",
     .annotations = 0},
    {.name = "submit_fiscal_report",
     .title = "Submit a fiscal device's monthly report",
     .description = "Records the figures of one monthly report of one fiscal device: kind payments (figures cash, car"
                 "d, other, total, storno) or vat (figures group_a, group_b, group_v, group_g, each group's rate a"
                 "s printed, and the total vat); source printed (a report the device printed: give file_id, the in"
                 "voices file record of the scan, unless it was read from the device journal) or zsum (the sum of "
                 "the month's daily Z reports of a device this system does not mirror, from the journal month summ"
                 "ary); the first and last Z numbers and how many Z reports. The papers reader submits what it rea"
                 "d with review naming the figures to check; a person submits with checked true after comparing wi"
                 "th the paper, and the reader can then no longer overwrite them. The answer compares the figures "
                 "with the receipts this system mirrors, or with the device's own Z sum. Refused for a closed mont"
                 "h. The change is immediate.",
     .schema = "{\"type\":\"object\",\"properties\":{\"device\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"descripti"
                 "on\":\"Label or id from devices.\"},\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descripti"
                 "on\":\"YYYY-MM. Default: previous month (devices: last three).\"},\"kind\":{\"type\":\"string\",\"enum\":[\""
                 "payments\",\"vat\"],\"description\":\"payments by payment type, vat by VAT group.\"},\"source\":{\"type\":\""
                 "string\",\"enum\":[\"printed\",\"zsum\"],\"description\":\"Default printed; zsum: the month's Z reports su"
                 "mmed.\"},\"currency\":{\"type\":\"string\",\"enum\":[\"EUR\",\"BGN\"],\"description\":\"Default EUR.\"},\"figures\""
                 ":{\"type\":\"object\",\"description\":\"In the currency printed; missing ones are 0. payments: cash, ca"
                 "rd, other, total, storno. vat: group_*, rate_* (percent as printed) and vat (all groups).\",\"prop"
                 "erties\":{\"cash\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},\"card\":{\"type\":\"numbe"
                 "r\",\"minimum\":-100000000,\"maximum\":100000000},\"other\":{\"type\":\"number\",\"minimum\":-100000000,\"maxi"
                 "mum\":100000000},\"total\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},\"storno\":{\"ty"
                 "pe\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},\"group_a\":{\"type\":\"number\",\"minimum\":-100"
                 "000000,\"maximum\":100000000},\"group_b\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000}"
                 ",\"group_v\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000},\"group_g\":{\"type\":\"number\""
                 ",\"minimum\":-100000000,\"maximum\":100000000},\"rate_a\":{\"type\":\"string\",\"maxLength\":5},\"rate_b\":{\"t"
                 "ype\":\"string\",\"maxLength\":5},\"rate_v\":{\"type\":\"string\",\"maxLength\":5},\"rate_g\":{\"type\":\"string\","
                 "\"maxLength\":5},\"vat\":{\"type\":\"number\",\"minimum\":-100000000,\"maximum\":100000000}},\"additionalProp"
                 "erties\":false},\"other_groups\":{\"type\":\"boolean\",\"description\":\"vat: turnover in groups \xd0\x94 to \xd0\x97."
                 "\"},\"first_z\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4294967295,\"description\":\"0 when not printe"
                 "d.\"},\"last_z\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4294967295,\"description\":\"0 when not print"
                 "ed.\"},\"z_count\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":255},\"file_id\":{\"type\":\"integer\",\"minimu"
                 "m\":1,\"maximum\":8192,\"description\":\"printed: the scan in invoices files.\"},\"review\":{\"type\":\"arra"
                 "y\",\"maxItems\":5,\"items\":{\"type\":\"string\",\"enum\":[\"cash\",\"card\",\"other\",\"total\",\"storno\",\"group_a"
                 "\",\"group_b\",\"group_v\",\"group_g\",\"vat\"]},\"description\":\"Figures for a person to check.\"},\"checked"
                 "\":{\"type\":\"boolean\",\"description\":\"A person compared them with the paper.\"}},\"required\":[\"device"
                 "\",\"kind\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "get_fiscal_month",
     .title = "Compare fiscal reports with receipts",
     .description = "For one month, per register (door, bar, other): the figures of each device's two reports as ente"
                 "red and where they came from; for devices whose receipts this system mirrors, the same figures c"
                 "omputed from those receipts for the calendar month (fiscal days end at midnight, not at the end "
                 "of the bar night) and the difference of each; for devices it does not mirror, the sum of their Z"
                 " reports, a printed report against it, and any gap in the Z numbers; and the figures waiting for"
                 " a person's check. The VAT split from receipts assumes the tip line is the only group A item. Re"
                 "ads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: previous month (devices: last three).\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_supplier_class",
     .title = "Set a supplier's expense class",
     .description = "Sets the expense class of a supplier, by EIK, for the profit and loss: stock, rent, utilities, s"
                 "ecurity, services, marketing, equipment, fees or other; none removes it. Applies to all its invo"
                 "ices, past and future, closed months included: their profit and loss and a package built again s"
                 "how the new class (the answer lists the closed months affected). The change is immediate and liv"
                 "es only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"eik\":{\"type\":\"string\",\"minLength\":9,\"maxLength\":13,\"description\""
                 ":\"9 or 13 digits.\"},\"class\":{\"type\":\"string\",\"enum\":[\"stock\",\"rent\",\"utilities\",\"security\",\"serv"
                 "ices\",\"marketing\",\"equipment\",\"fees\",\"other\",\"none\"],\"description\":\"none removes it.\"}},\"require"
                 "d\":[\"eik\",\"class\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "get_month_pnl",
     .title = "Show the month's profit and loss",
     .description = "Computes the profit and loss of one month. view accounting (default) shows what the documents su"
                 "pport: sales net of VAT from the fiscal reports (or from the receipts where a report is missing,"
                 " labelled so), tips apart, purchases from invoices by supplier class (by tax event date; fee inv"
                 "oices apart), fees, salaries, contributions and other taxes from explained bank and cash money, "
                 "and the result; VAT paid or refunded is shown below the result, not in it. view real also subtra"
                 "cts the undocumented expenses (money explained as undocumented: shift pay, purchases without inv"
                 "oice, other) and shows shift pay owed by the shifts against shift pay paid. view both shows the "
                 "two side by side. The month need not be closed; an open month's figures can change. Reads only; "
                 "the real view is never exported.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: previous month (devices: last three).\"},\"view\":{\"type\":\"string\",\"enum\":[\"ac"
                 "counting\",\"real\",\"both\"],\"description\":\"Default accounting.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "export_month",
     .title = "Export the accountant's package",
     .description = "For the pack program: returns one part of the accountant's package of a closed month as CSV (UTF"
                 "-8, ';' separated, decimal point, dates YYYY-MM-DD, one header row): manifest (text), files (whi"
                 "ch source files to copy and the name each gets), bank_lines, fiscal, purchases or cash. Long par"
                 "ts come in pages; call again with offset. Only documented records are exported: undocumented exp"
                 "enses and the real profit and loss never are; the cash part ends with one line for the month's c"
                 "ash without documents as a net amount. Staff schedules and hours come from labour.export. Reads "
                 "only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: previous month (devices: last three).\"},\"part\":{\"type\":\"string\",\"enum\":[\"ma"
                 "nifest\",\"files\",\"bank_lines\",\"fiscal\",\"purchases\",\"cash\"]},\"offset\":{\"type\":\"integer\",\"minimum\":"
                 "0,\"maximum\":65535,\"description\":\"From a cut answer's last line.\"}},\"required\":[\"month\",\"part\"],\""
                 "additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "close_month",
     .title = "Close a month",
     .description = "Closes a month once every step is done or waived and it is the 8th of the next month or later: s"
                 "tores the month's figures, after which bank statements, lines, matches and fiscal reports of tha"
                 "t month are refused until it is reopened. Refused with the open steps listed when the month is n"
                 "ot ready. Then build the package with the pack program. The change is immediate.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: previous month (devices: last three).\"}},\"required\":[\"month\"],\"additionalPr"
                 "operties\":false}",
     .annotations = 0},
    {.name = "reopen_month",
     .title = "Reopen a closed month",
     .description = "Reopens a closed month so that its books can be changed; give the reason (at most 56 bytes). The"
                 " package already sent becomes out of date: close the month again and send the new package. The c"
                 "hange is immediate.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description"
                 "\":\"YYYY-MM. Default: previous month (devices: last three).\"},\"reason\":{\"type\":\"string\",\"minLengt"
                 "h\":1,\"maxLength\":56,\"description\":\"No line breaks.\"}},\"required\":[\"month\",\"reason\"],\"additionalP"
                 "roperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
};

const declare_table books_table = {
    .tools = books_rows,
    .tool_count = BOOKS_TOOLS,
};
