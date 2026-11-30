#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

_Static_assert(LEDGERTOOL_RANGE_MAX_NIGHTS == 366, "the descriptions say at most 366 nights and the schemas 365 days");
_Static_assert(LEDGERTOOL_DEFAULT_NIGHTS == 7, "list_cash_ledger says from_date defaults to 6 nights before to_date");
_Static_assert(LEDGER_ENTRY_MAX_CENTS == 2000000, "add_cash_entry says at most 20000");
_Static_assert(LEDGER_COUNT_MAX_CENTS == 10000000, "record_cash_count says at most 100000 in all");
_Static_assert(LEDGER_COUNTERPARTY_MAX == 32, "add_cash_entry says at most 32 bytes");
_Static_assert(LEDGER_NOTE_MAX == 768, "the notes are at most 768 bytes");
_Static_assert(LEDGER_REASON_MAX == 52, "void_cash_entry says at most 52 bytes");
_Static_assert(LEDGER_PIECES_MAX == 9999, "record_cash_count says 0 to 9999 pieces");
_Static_assert(LEDGER_LINES_CAP == 6656, "the list_cash_ledger schema says offset at most 6656");
_Static_assert(LEDGER_COUNTS_CAP == 512, "the list_cash_counts schema says offset at most 512");
_Static_assert(LEDGER_ENTRIES_CAP == 6144, "the entry id schemas say at most 6144");
_Static_assert(LEDGER_DENOMINATIONS == 9, "the pieces schema lists nine denominations");

static const char list_description[] =
    "Lists the club's cash ledger line by line for a range of nights, oldest first: every cash entry (cash put into or "
    "taken out of the club's cash) and every cash count, with the book balance after each entry. Give from_date and "
    "to_date (YYYY-MM-DD, the nights, both included, at most 366 nights); to_date defaults to the current night and "
    "from_date to 6 nights before to_date. Optionally give kind, category or direction to list only matching entries; "
    "counts are then not listed. Voided entries are listed, marked VOIDED, and count for nothing. Each line gives the "
    "entry or count id, the amount, kind and category, the till for till takings, the counterparty, who recorded it "
    "and when, and the note; a count line gives the counted cash, the book balance before it, the difference and "
    "whether it was booked as a correction. Amounts are euro; times are local time. A long answer stops after a whole "
    "line and its last line gives the offset that continues it. Reads only; changes nothing.";

static const char list_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"from_date\":{\"type\":\"string\",\"description\":\"First night, YYYY-MM-DD; default 6 nights before to_date.\"},"
    "\"to_date\":{\"type\":\"string\",\"description\":\"Last night, YYYY-MM-DD, at most 365 days after from_date; "
    "default the current night.\"},"
    "\"kind\":{\"type\":\"string\",\"enum\":[\"income\",\"expense\",\"refund\",\"transfer\",\"correction\","
    "\"opening\"],\"description\":\"Only entries of this kind.\"},"
    "\"category\":{\"type\":\"string\",\"enum\":[\"operations\",\"supplies\",\"materials\",\"delivery_handling\","
    "\"supplier_delivery\",\"transport_waste\",\"staff_advance\",\"owner_transfer\",\"pass_through\","
    "\"count_reconciliation\"],\"description\":\"Only entries of this category.\"},"
    "\"direction\":{\"type\":\"string\",\"enum\":[\"in\",\"out\"],\"description\":\"Only cash put in, or only cash "
    "taken out.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":6656,\"description\":\"Matching lines to skip; the "
    "last "
    "line of a cut answer gives it.\"}},"
    "\"additionalProperties\":false}";

static const char balance_description[] =
    "Shows the book balance of the club's cash (the sum of every cash entry not voided) now, or after the night given "
    "as date (YYYY-MM-DD), with the last cash count up to then: what was counted, by whom and when, what the book said "
    "before it, the difference and whether it was booked as a correction, and the cash put in and taken out since. "
    "Amounts are euro; times are local time. Reads only; changes nothing.";

static const char balance_schema[] =
    "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"A night as YYYY-MM-DD; "
    "default now.\"}},\"additionalProperties\":false}";

static const char summary_description[] =
    "Sums the club's cash ledger over a range of nights: the book balance before and after, cash put in and taken out "
    "by kind and category, the cash counts and their differences, and night by night the cash of the point-of-sale "
    "(POS) receipts against the till cash booked into the ledger for that night. Give from_date and to_date "
    "(YYYY-MM-DD, both included, at most 366 nights). POS cash is the cash paid on the night's receipts, refunds "
    "subtracted, tips recorded at the POS included; nights with only imported night totals have no POS cash figure. "
    "Voided entries are not counted. Amounts are euro. A long answer stops after a whole night and its last line gives "
    "the offset that continues it. Reads only; changes nothing.";

static const char summary_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"from_date\":{\"type\":\"string\",\"description\":\"First night, YYYY-MM-DD.\"},"
    "\"to_date\":{\"type\":\"string\",\"description\":\"Last night, YYYY-MM-DD, at most 365 days after from_date.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":366,\"description\":\"Nights of the till list to skip; "
    "the last line of a cut answer gives it.\"}},"
    "\"required\":[\"from_date\",\"to_date\"],\"additionalProperties\":false}";

static const char counts_description[] =
    "Lists the cash counts of a range of nights, oldest first: who counted and when, the notes and coins counted, the "
    "book balance before the count, the difference (counted minus book) with how serious it is, whether it was booked "
    "as a correction, and the cash put in and taken out since the count before. Give from_date and to_date "
    "(YYYY-MM-DD, both included, at most 366 nights); to_date defaults to the current night and from_date to 365 "
    "nights before it. Amounts are euro; times are local time. A long answer stops after a whole count and its last "
    "line gives the offset that continues it. Reads only; changes nothing.";

static const char counts_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"from_date\":{\"type\":\"string\",\"description\":\"First night, YYYY-MM-DD; default 365 nights before "
    "to_date.\"},"
    "\"to_date\":{\"type\":\"string\",\"description\":\"Last night, YYYY-MM-DD, at most 365 days after from_date; "
    "default the current night.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":512,\"description\":\"Counts to skip; the last line of "
    "a cut answer gives it.\"}},"
    "\"additionalProperties\":false}";

static const char add_description[] =
    "Records one movement of the club's cash: cash put in (direction in) or taken out (direction out), for example "
    "till takings, a supplier or a crew member paid in cash, a cash refund, or cash moved to or from the owner or a "
    "bank. Needs direction, amount (euro, at most two decimals, at most 20000), counterparty (who paid or was paid, "
    "or where the cash went; at most 32 bytes: about 16 Cyrillic or 32 Latin letters) and note (what it was for; at "
    "most 768 bytes). date (YYYY-MM-DD, the night it belongs to; a night runs from noon to noon) defaults to the "
    "current night. kind defaults to income for in and expense for out; give refund for cash given back to a guest, "
    "transfer for cash moved to or from the owner, a staff member's own money or a bank (category owner_transfer, "
    "staff_advance or pass_through), correction to book a count difference by hand (category count_reconciliation), "
    "opening only as the very first line of an empty ledger. category defaults to operations; an expense may also be "
    "supplies, materials, delivery_handling, supplier_delivery or transport_waste. till (door or bar) marks income "
    "taken from that till. The entry goes after every line already booked for its night. It is refused when that "
    "would put it before a cash count of a later night, unless before_count is true; before_count true also puts it "
    "before the first count of its own night (for a payout forgotten before that count). The answer then shows how "
    "each count's difference changed. To correct an entry, void it with void_cash_entry and call this with "
    "replaces_entry_id: every field not given is copied from the voided entry. The change is immediate and lives only "
    "in this system. Entries are never edited or deleted.";

static const char add_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"direction\":{\"type\":\"string\",\"enum\":[\"in\",\"out\"],\"description\":\"in: cash put into the club's "
    "cash; out: cash taken out. Required unless replaces_entry_id is given.\"},"
    "\"amount\":{\"type\":\"number\",\"minimum\":0.01,\"maximum\":20000,\"description\":\"Euro, at most two decimals, "
    "for example 45.50. Required unless replaces_entry_id is given.\"},"
    "\"counterparty\":{\"type\":\"string\",\"description\":\"Who paid or was paid, or where the cash went; 1 to 32 "
    "bytes. Required unless replaces_entry_id is given.\"},"
    "\"note\":{\"type\":\"string\",\"description\":\"What it was for; 1 to 768 bytes. Required unless "
    "replaces_entry_id is given.\"},"
    "\"date\":{\"type\":\"string\",\"description\":\"The night as YYYY-MM-DD; default the current night.\"},"
    "\"kind\":{\"type\":\"string\",\"enum\":[\"income\",\"expense\",\"refund\",\"transfer\",\"correction\","
    "\"opening\"],\"description\":\"Default income for in, expense for out.\"},"
    "\"category\":{\"type\":\"string\",\"enum\":[\"operations\",\"supplies\",\"materials\",\"delivery_handling\","
    "\"supplier_delivery\",\"transport_waste\",\"staff_advance\",\"owner_transfer\",\"pass_through\","
    "\"count_reconciliation\"],\"description\":\"Default operations (count_reconciliation for a correction).\"},"
    "\"till\":{\"type\":\"string\",\"enum\":[\"door\",\"bar\"],\"description\":\"Income taken from this till.\"},"
    "\"replaces_entry_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":6144,\"description\":\"A voided entry this "
    "one enters again; fields not given are copied from it.\"},"
    "\"before_count\":{\"type\":\"boolean\",\"description\":\"true to allow the entry before a cash count, which "
    "changes that count's difference.\"}},"
    "\"additionalProperties\":false}";

static const char void_description[] =
    "Voids one entry of the cash ledger: it stays listed, marked VOIDED with who voided it, when and why, and no "
    "longer "
    "counts in the balance. Give entry_id (from list_cash_ledger) and reason (at most 52 bytes: about 26 Cyrillic or "
    "52 Latin letters). Voiding an entry that lies before a cash count changes that count's difference and needs "
    "before_count true; the answer shows how each count's difference changed. A void cannot be undone; to enter the "
    "entry again with the right values call add_cash_entry with replaces_entry_id, which copies every field not "
    "given. The change is immediate and lives only in this system.";

static const char void_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"entry_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":6144,\"description\":\"The entry to void, from "
    "list_cash_ledger.\"},"
    "\"reason\":{\"type\":\"string\",\"description\":\"Why it is voided; 1 to 52 bytes.\"},"
    "\"before_count\":{\"type\":\"boolean\",\"description\":\"true to allow voiding an entry that lies before a cash "
    "count, which changes that count's difference.\"}},"
    "\"required\":[\"entry_id\",\"reason\"],\"additionalProperties\":false}";

static const char count_description[] =
    "Records a count of the club's cash and compares it with the book balance; the difference (counted minus book) is "
    "always shown. Book the night's takings and payouts first: the count is compared with every entry booked so far "
    "and goes after them; it is refused when the ledger already has lines for a later night. Give the counted notes "
    "and coins as pieces, an object from denomination in euro (500, 200, 100, 50, 20, 10, 5, 2, 1) to the number of "
    "pieces (0 to 9999), plus coins (euro, other coins, at most two decimals), or give only total (euro) when the "
    "pieces were not counted; at most 100000 in all. date (YYYY-MM-DD) is the night whose cash is counted and defaults "
    "to the current night (a night runs from noon to noon, so a count at 05:00 belongs to the night before). "
    "book_difference (default true) also books the difference as a correction entry, so the book follows the counted "
    "cash from here on; give false to leave the book as it is, for example while payouts are still being collected. A "
    "note (at most 768 bytes) is optional. The change is immediate and lives only in this system.";

static const char count_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"date\":{\"type\":\"string\",\"description\":\"The night as YYYY-MM-DD; default the current night.\"},"
    "\"pieces\":{\"type\":\"object\",\"properties\":{"
    "\"500\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"200\":{\"type\":\"integer\",\"minimum\":0,"
    "\"maximum\":9999},\"100\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"50\":{\"type\":\"integer\","
    "\"minimum\":0,\"maximum\":9999},\"20\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"10\":{\"type\":"
    "\"integer\",\"minimum\":0,\"maximum\":9999},\"5\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"2\":"
    "{\"type\":\"integer\",\"minimum\":0,\"maximum\":9999},\"1\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":"
    "9999}},\"additionalProperties\":false,\"description\":\"Pieces counted per denomination in euro.\"},"
    "\"coins\":{\"type\":\"number\",\"minimum\":0,\"maximum\":100000,\"description\":\"Euro in coins not given as "
    "pieces.\"},"
    "\"total\":{\"type\":\"number\",\"minimum\":0,\"maximum\":100000,\"description\":\"The counted euro, when no "
    "pieces are given; with pieces it must match.\"},"
    "\"book_difference\":{\"type\":\"boolean\",\"description\":\"Default true: book the difference as a correction "
    "entry.\"},"
    "\"note\":{\"type\":\"string\",\"description\":\"Optional, at most 768 bytes.\"}},"
    "\"additionalProperties\":false}";

static const char till_description[] =
    "Books the cash of one night's point-of-sale (POS) receipts into the cash ledger as one income entry for both "
    "tills: the cash paid on the night's completed receipts, refunds subtracted, tips recorded at the POS included. "
    "Give date (YYYY-MM-DD, the night). A night that is not final yet is booked with the receipts taken in so far, and "
    "the answer says so. Refused when that night already has till cash booked (void that entry first) and for nights "
    "that have only imported night totals; nothing is booked for a night without POS cash. The entry goes after every "
    "line already booked for its night; before_count works as in add_cash_entry. The change is immediate and lives "
    "only in this system; it changes neither the POS nor the income figures.";

static const char till_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"date\":{\"type\":\"string\",\"description\":\"The night as YYYY-MM-DD.\"},"
    "\"before_count\":{\"type\":\"boolean\",\"description\":\"true to allow the entry before a cash count, which "
    "changes that count's difference.\"}},"
    "\"required\":[\"date\"],\"additionalProperties\":false}";

static const mcp_tool_t ledgertool_tools[] = {
    {{"list_cash_ledger", 16}, {"List the cash ledger", 20}, {list_description, sizeof list_description - 1u},
     {list_schema, sizeof list_schema - 1u}, ledgertool_list_cash_ledger, MCP_TOOL_READ_ONLY},
    {{"get_cash_balance", 16}, {"Get the cash balance", 20}, {balance_description, sizeof balance_description - 1u},
     {balance_schema, sizeof balance_schema - 1u}, ledgertool_get_cash_balance, MCP_TOOL_READ_ONLY},
    {{"get_cash_summary", 16}, {"Summarize the cash ledger", 25},
     {summary_description, sizeof summary_description - 1u}, {summary_schema, sizeof summary_schema - 1u},
     ledgertool_get_cash_summary, MCP_TOOL_READ_ONLY},
    {{"list_cash_counts", 16}, {"List cash counts", 16}, {counts_description, sizeof counts_description - 1u},
     {counts_schema, sizeof counts_schema - 1u}, ledgertool_list_cash_counts, MCP_TOOL_READ_ONLY},
    {{"add_cash_entry", 14}, {"Add a cash entry", 16}, {add_description, sizeof add_description - 1u},
     {add_schema, sizeof add_schema - 1u}, ledgertool_add_cash_entry, 0},
    {{"void_cash_entry", 15}, {"Void a cash entry", 17}, {void_description, sizeof void_description - 1u},
     {void_schema, sizeof void_schema - 1u}, ledgertool_void_cash_entry, MCP_TOOL_DESTRUCTIVE},
    {{"record_cash_count", 17}, {"Record a cash count", 19}, {count_description, sizeof count_description - 1u},
     {count_schema, sizeof count_schema - 1u}, ledgertool_record_cash_count, 0},
    {{"book_till_cash", 14}, {"Book a night's till cash", 24}, {till_description, sizeof till_description - 1u},
     {till_schema, sizeof till_schema - 1u}, ledgertool_book_till_cash, 0},
};

ledgertool_ctx_t *ledgertool_bound(void *ctx) {
    ledgertool_ctx_t *bound = ctx;
    if (bound == NULL || bound->ledger == NULL || bound->texts == NULL) return NULL;
    if (bound->sales == NULL || bound->people == NULL || bound->env.call == NULL) return NULL;
    return bound;
}

int64_t ledgertool_now(const ledgertool_ctx_t *ctx) {
    return ctx->env.call->now_utc;
}

int32_t ledgertool_current_night(const ledgertool_ctx_t *ctx) {
    return eutime_night(ledgertool_now(ctx), CLUB_UTC_OFFSET_S);
}

int32_t ledgertool_listing_night(int32_t night) {
    if (night < LEDGER_NIGHT_MIN) return LEDGER_NIGHT_MIN;
    return night > LEDGER_NIGHT_MAX ? LEDGER_NIGHT_MAX : night;
}

static bool ledgertool_bind(void *ctx, const club_env_t *env) {
    ledgertool_ctx_t *bound = ctx;
    if (bound == NULL) return false;
    memset(bound, 0, sizeof *bound);
    if (env == NULL || env->call == NULL) return false;
    bound->ledger = club_slice(env, LEDGER_SLICE);
    bound->texts = club_slice(env, LEDGER_TEXTS_SLICE);
    bound->sales = club_slice(env, SALES_SLICE);
    bound->people = club_slice(env, CLUB_SLICE_PEOPLE);
    bound->env = *env;
    if (ledgertool_bound(bound) != NULL) return true;
    memset(bound, 0, sizeof *bound);
    return false;
}

const club_toolset_t ledgertool_toolset = {
    "cash", ledgertool_tools, sizeof ledgertool_tools / sizeof ledgertool_tools[0], sizeof(ledgertool_ctx_t),
    ledgertool_bind,
};
