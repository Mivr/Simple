#include "systems/money/money/catalog/money_catalog.h"

const declare_tool money_rows[MONEY_TOOLS] = {
    {.name = "get_night_income",
     .title = "Get one night's income",
     .description = "Shows the income of one night at the club. Give either date (YYYY-MM-DD, the local date the night st"
                   "arts; a night runs from noon to noon local time) or event_id (the UUID of a calendar event; its nigh"
                   "t is the one its start falls in). The answer says whether the night is final (all its receipts taken"
                   " in) or still running, and gives the calendar event(s) of the night, income split bar / door / other"
                   ", payments split cash / card / other, tips, receipt counts, and the forecast with the difference to "
                   "expected in euro and percent. All amounts are euro, gross (VAT included), from the receipts of the p"
                   "oint-of-sale system (POS) or, for nights before it, from imported night totals (bar and door only). "
                   "Income does not include tips. Tips are tips recorded at the bar's POS; tips given on the card termin"
                   "al's own prompt are not included. Times are local time. Reads only; changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night as YY"
              "YY-MM-DD, the local date it starts.\"},\"event_id\":{\"type\":\"string\",\"description\":\"UUID of a"
              " calendar event; its night is used.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_income",
     .title = "List income by night",
     .description = "Lists income night by night for a range of nights, with a totals line. Give from_date and to_date (Y"
                   "YYY-MM-DD, the local dates the nights start, both included, at most 62 nights). Lists only nights th"
                   "at have income, a forecast or a calendar event. Each line gives the night's state (final, not final,"
                   " not started, or imported for nights before the point-of-sale system), income split bar / door / oth"
                   "er, payments cash / card / other, tips, receipts and voids, the forecast with the difference to expe"
                   "cted, and the event names. All amounts are euro, gross (VAT included). Income does not include tips."
                   " Tips are tips recorded at the bar's POS; tips given on the card terminal's own prompt are not inclu"
                   "ded. A long answer stops after a whole night and its last line gives the offset that continues it. R"
                   "eads only; changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"First nigh"
              "t, YYYY-MM-DD.\"},\"to_date\":{\"type\":\"string\",\"description\":\"Last night, YYYY-MM-DD, at most"
              " 61 days after from_date.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":62,\"descrip"
              "tion\":\"Listed nights to skip; the last line of a cut answer gives it.\"}},\"required\":[\"from_dat"
              "e\",\"to_date\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_night_forecast",
     .title = "Set a night's forecast",
     .description = "Sets the forecast for one night by hand: expected income, optionally low and high, optionally the ex"
                   "pected bar and door parts. Give date (YYYY-MM-DD, the local date the night starts) and amounts in eu"
                   "ro, gross (VAT included), with at most two decimals; low must not be above expected, high not below "
                   "it, and bar plus door not above it. The forecast replaces any earlier forecast of that night, import"
                   "ed or by hand; the earlier one is not kept for display. It is refused when the stored forecast was m"
                   "ade later than this call. The change is immediate and lives only in this system; nothing is sent to "
                   "an outside system. It does not change income.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night as YY"
              "YY-MM-DD, the local date it starts.\"},\"expected\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1"
              "000000,\"description\":\"Expected income in euro, gross.\"},\"low\":{\"type\":\"number\",\"minimum\""
              ":0,\"maximum\":1000000,\"description\":\"Low end of the forecast in euro.\"},\"high\":{\"type\":\"nu"
              "mber\",\"minimum\":0,\"maximum\":1000000,\"description\":\"High end of the forecast in euro.\"},\"ba"
              "r\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000000,\"description\":\"Expected bar income in "
              "euro.\"},\"door\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000000,\"description\":\"Expected "
              "door income in euro.\"}},\"required\":[\"date\",\"expected\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_cash_ledger",
     .title = "List the cash ledger",
     .description = "Lists the club's cash ledger line by line for a range of nights, oldest first: every cash entry (cas"
                   "h put into or taken out of the club's cash) and every cash count, with the book balance after each e"
                   "ntry. Give from_date and to_date (YYYY-MM-DD, the nights, both included, at most 366 nights); to_dat"
                   "e defaults to the current night and from_date to 6 nights before to_date. Optionally give kind, cate"
                   "gory or direction to list only matching entries; counts are then not listed. Voided entries are list"
                   "ed, marked VOIDED, and count for nothing. Each line gives the entry or count id, the amount, kind an"
                   "d category, the till for till takings, the counterparty, who recorded it and when, and the note; a c"
                   "ount line gives the counted cash, the book balance before it, the difference and whether it was book"
                   "ed as a correction. Amounts are euro; times are local time. A long answer stops after a whole line a"
                   "nd its last line gives the offset that continues it. Reads only; changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"First nigh"
              "t, YYYY-MM-DD; default 6 nights before to_date.\"},\"to_date\":{\"type\":\"string\",\"description\":"
              "\"Last night, YYYY-MM-DD, at most 365 days after from_date; default the current night.\"},\"kind\":{"
              "\"type\":\"string\",\"enum\":[\"income\",\"expense\",\"refund\",\"transfer\",\"correction\",\"openin"
              "g\"],\"description\":\"Only entries of this kind.\"},\"category\":{\"type\":\"string\",\"enum\":[\"o"
              "perations\",\"supplies\",\"materials\",\"delivery_handling\",\"supplier_delivery\",\"transport_waste"
              "\",\"staff_advance\",\"owner_transfer\",\"pass_through\",\"count_reconciliation\"],\"description\":"
              "\"Only entries of this category.\"},\"direction\":{\"type\":\"string\",\"enum\":[\"in\",\"out\"],\"d"
              "escription\":\"Only cash put in, or only cash taken out.\"},\"offset\":{\"type\":\"integer\",\"minim"
              "um\":0,\"maximum\":6656,\"description\":\"Matching lines to skip; the last line of a cut answer give"
              "s it.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_cash_balance",
     .title = "Get the cash balance",
     .description = "Shows the book balance of the club's cash (the sum of every cash entry not voided) now, or after the"
                   " night given as date (YYYY-MM-DD), with the last cash count up to then: what was counted, by whom an"
                   "d when, what the book said before it, the difference and whether it was booked as a correction, and "
                   "the cash put in and taken out since. Amounts are euro; times are local time. Reads only; changes not"
                   "hing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"A night as YYYY"
              "-MM-DD; default now.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_cash_summary",
     .title = "Summarize the cash ledger",
     .description = "Sums the club's cash ledger over a range of nights: the book balance before and after, cash put in a"
                   "nd taken out by kind and category, the cash counts and their differences, and night by night the cas"
                   "h of the point-of-sale (POS) receipts against the till cash booked into the ledger for that night. G"
                   "ive from_date and to_date (YYYY-MM-DD, both included, at most 366 nights). POS cash is the cash paid"
                   " on the night's receipts, refunds subtracted, tips recorded at the POS included; nights with only im"
                   "ported night totals have no POS cash figure. Voided entries are not counted. Amounts are euro. A lon"
                   "g answer stops after a whole night and its last line gives the offset that continues it. Reads only;"
                   " changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"First nigh"
              "t, YYYY-MM-DD.\"},\"to_date\":{\"type\":\"string\",\"description\":\"Last night, YYYY-MM-DD, at most"
              " 365 days after from_date.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":366,\"descr"
              "iption\":\"Nights of the till list to skip; the last line of a cut answer gives it.\"}},\"required\""
              ":[\"from_date\",\"to_date\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_cash_counts",
     .title = "List cash counts",
     .description = "Lists the cash counts of a range of nights, oldest first: who counted and when, the notes and coins "
                   "counted, the book balance before the count, the difference (counted minus book) with how serious it "
                   "is, whether it was booked as a correction, and the cash put in and taken out since the count before."
                   " Give from_date and to_date (YYYY-MM-DD, both included, at most 366 nights); to_date defaults to the"
                   " current night and from_date to 365 nights before it. Amounts are euro; times are local time. A long"
                   " answer stops after a whole count and its last line gives the offset that continues it. Reads only; "
                   "changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"from_date\":{\"type\":\"string\",\"description\":\"First nigh"
              "t, YYYY-MM-DD; default 365 nights before to_date.\"},\"to_date\":{\"type\":\"string\",\"description"
              "\":\"Last night, YYYY-MM-DD, at most 365 days after from_date; default the current night.\"},\"offse"
              "t\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":512,\"description\":\"Counts to skip; the last l"
              "ine of a cut answer gives it.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "add_cash_entry",
     .title = "Add a cash entry",
     .description = "Records one movement of the club's cash: cash put in (direction in) or taken out (direction out), fo"
                   "r example till takings, a supplier or a crew member paid in cash, a cash refund, or cash moved to or"
                   " from the owner or a bank. Needs direction, amount (euro, at most two decimals, at most 20000), coun"
                   "terparty (who paid or was paid, or where the cash went; at most 32 bytes: about 16 Cyrillic or 32 La"
                   "tin letters) and note (what it was for; at most 768 bytes). date (YYYY-MM-DD, the night it belongs t"
                   "o; a night runs from noon to noon) defaults to the current night. kind defaults to income for in and"
                   " expense for out; give refund for cash given back to a guest, transfer for cash moved to or from the"
                   " owner, a staff member's own money or a bank (category owner_transfer, staff_advance or pass_through"
                   "), correction to book a count difference by hand (category count_reconciliation), opening only as th"
                   "e very first line of an empty ledger. category defaults to operations; an expense may also be suppli"
                   "es, materials, delivery_handling, supplier_delivery or transport_waste. till (door or bar) marks inc"
                   "ome taken from that till. The entry goes after every line already booked for its night. It is refuse"
                   "d when that would put it before a cash count of a later night, unless before_count is true; before_c"
                   "ount true also puts it before the first count of its own night (for a payout forgotten before that c"
                   "ount). The answer then shows how each count's difference changed. To correct an entry, void it with "
                   "void_cash_entry and call this with replaces_entry_id: every field not given is copied from the voide"
                   "d entry. The change is immediate and lives only in this system. Entries are never edited or deleted.",
     .schema = "{\"type\":\"object\",\"properties\":{\"direction\":{\"type\":\"string\",\"enum\":[\"in\",\"out\"],\""
              "description\":\"in: cash put into the club's cash; out: cash taken out. Required unless replaces_ent"
              "ry_id is given.\"},\"amount\":{\"type\":\"number\",\"minimum\":0.01,\"maximum\":20000,\"description"
              "\":\"Euro, at most two decimals, for example 45.50. Required unless replaces_entry_id is given.\"},"
              "\"counterparty\":{\"type\":\"string\",\"description\":\"Who paid or was paid, or where the cash went"
              "; 1 to 32 bytes. Required unless replaces_entry_id is given.\"},\"note\":{\"type\":\"string\",\"desc"
              "ription\":\"What it was for; 1 to 768 bytes. Required unless replaces_entry_id is given.\"},\"date\""
              ":{\"type\":\"string\",\"description\":\"The night as YYYY-MM-DD; default the current night.\"},\"kin"
              "d\":{\"type\":\"string\",\"enum\":[\"income\",\"expense\",\"refund\",\"transfer\",\"correction\",\"o"
              "pening\"],\"description\":\"Default income for in, expense for out.\"},\"category\":{\"type\":\"stri"
              "ng\",\"enum\":[\"operations\",\"supplies\",\"materials\",\"delivery_handling\",\"supplier_delivery\""
              ",\"transport_waste\",\"staff_advance\",\"owner_transfer\",\"pass_through\",\"count_reconciliation\"]"
              ",\"description\":\"Default operations (count_reconciliation for a correction).\"},\"till\":{\"type\""
              ":\"string\",\"enum\":[\"door\",\"bar\"],\"description\":\"Income taken from this till.\"},\"replaces"
              "_entry_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":6144,\"description\":\"A voided entry th"
              "is one enters again; fields not given are copied from it.\"},\"before_count\":{\"type\":\"boolean\","
              "\"description\":\"true to allow the entry before a cash count, which changes that count's difference"
              ".\"}},\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "void_cash_entry",
     .title = "Void a cash entry",
     .description = "Voids one entry of the cash ledger: it stays listed, marked VOIDED with who voided it, when and why,"
                   " and no longer counts in the balance. Give entry_id (from list_cash_ledger) and reason (at most 52 b"
                   "ytes: about 26 Cyrillic or 52 Latin letters). Voiding an entry that lies before a cash count changes"
                   " that count's difference and needs before_count true; the answer shows how each count's difference c"
                   "hanged. A void cannot be undone; to enter the entry again with the right values call add_cash_entry "
                   "with replaces_entry_id, which copies every field not given. The change is immediate and lives only i"
                   "n this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"entry_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":61"
              "44,\"description\":\"The entry to void, from list_cash_ledger.\"},\"reason\":{\"type\":\"string\",\""
              "description\":\"Why it is voided; 1 to 52 bytes.\"},\"before_count\":{\"type\":\"boolean\",\"descrip"
              "tion\":\"true to allow voiding an entry that lies before a cash count, which changes that count's di"
              "fference.\"}},\"required\":[\"entry_id\",\"reason\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "record_cash_count",
     .title = "Record a cash count",
     .description = "Records a count of the club's cash and compares it with the book balance; the difference (counted mi"
                   "nus book) is always shown. Book the night's takings and payouts first: the count is compared with ev"
                   "ery entry booked so far and goes after them; it is refused when the ledger already has lines for a l"
                   "ater night. Give the counted notes and coins as pieces, an object from denomination in euro (500, 20"
                   "0, 100, 50, 20, 10, 5, 2, 1) to the number of pieces (0 to 9999), plus coins (euro, other coins, at "
                   "most two decimals), or give only total (euro) when the pieces were not counted; at most 100000 in al"
                   "l. date (YYYY-MM-DD) is the night whose cash is counted and defaults to the current night (a night r"
                   "uns from noon to noon, so a count at 05:00 belongs to the night before). book_difference (default tr"
                   "ue) also books the difference as a correction entry, so the book follows the counted cash from here "
                   "on; give false to leave the book as it is, for example while payouts are still being collected. A no"
                   "te (at most 768 bytes) is optional. The change is immediate and lives only in this system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night as YY"
              "YY-MM-DD; default the current night.\"},\"pieces\":{\"type\":\"object\",\"properties\":{\"500\":{\"t"
              "ype\":\"integer\",\"minimum\":0,\"maximum\":9999},\"200\":{\"type\":\"integer\",\"minimum\":0,\"maxi"
              "mum\":9999},\"100\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"50\":{\"type\":\"integer"
              "\",\"minimum\":0,\"maximum\":9999},\"20\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"10"
              "\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"5\":{\"type\":\"integer\",\"minimum\":0,"
              "\"maximum\":9999},\"2\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"1\":{\"type\":\"inte"
              "ger\",\"minimum\":0,\"maximum\":9999}},\"additionalProperties\":false,\"description\":\"Pieces count"
              "ed per denomination in euro.\"},\"coins\":{\"type\":\"number\",\"minimum\":0,\"maximum\":100000,\"de"
              "scription\":\"Euro in coins not given as pieces.\"},\"total\":{\"type\":\"number\",\"minimum\":0,\"m"
              "aximum\":100000,\"description\":\"The counted euro, when no pieces are given; with pieces it must ma"
              "tch.\"},\"book_difference\":{\"type\":\"boolean\",\"description\":\"Default true: book the differenc"
              "e as a correction entry.\"},\"note\":{\"type\":\"string\",\"description\":\"Optional, at most 768 by"
              "tes.\"}},\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "book_till_cash",
     .title = "Book a night's till cash",
     .description = "Books the cash of one night's point-of-sale (POS) receipts into the cash ledger as one income entry "
                   "for both tills: the cash paid on the night's completed receipts, refunds subtracted, tips recorded a"
                   "t the POS included. Give date (YYYY-MM-DD, the night). A night that is not final yet is booked with "
                   "the receipts taken in so far, and the answer says so. Refused when that night already has till cash "
                   "booked (void that entry first) and for nights that have only imported night totals; nothing is booke"
                   "d for a night without POS cash. The entry goes after every line already booked for its night; before"
                   "_count works as in add_cash_entry. The change is immediate and lives only in this system; it changes"
                   " neither the POS nor the income figures.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night as YY"
              "YY-MM-DD.\"},\"before_count\":{\"type\":\"boolean\",\"description\":\"true to allow the entry before"
              " a cash count, which changes that count's difference.\"}},\"required\":[\"date\"],\"additionalProper"
              "ties\":false}",
     .annotations = 0},
};

const declare_table money_table = {
    .tools = money_rows,
    .tool_count = MONEY_TOOLS,
};
