#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

static const char add_args[] = "{\"direction\":\"out\",\"amount\":5,\"counterparty\":\"Shop\",\"note\":\"tape\"}";
static const ltfx_receipt_t cash_ten = {SALES_REG_BAR, SALES_KIND_SALE, 1000, 0};
static char g_args[2048];

static bool open_ledger(void) {
    ledger_entry_t entry = ltfx_entry("2026-12-04", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 10000);
    if (!ltfx_open(ltfx_local("2026-12-06", 18, 0))) return false;
    return ltfx_add(&entry, "Door till", "door cash") == 1 && ltfx_receipts(1, 2, "2026-12-05", &cash_ten);
}

static const char *failed(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = ltfx_call(tool, arguments, &is_error);
    return is_error ? text : "(not an error)";
}

static void t_a_submit_that_fails_is_reported_as_not_recorded(ctest_t *t) {
    CHECK(t, open_ledger());
    ltfx_fail_submit(1);
    CHECK_EQ_STR(t, failed("add_cash_entry", add_args), "Not added: the change could not be recorded.\n");
    ltfx_fail_submit(1);
    CHECK_EQ_STR(t, failed("void_cash_entry", "{\"entry_id\":1,\"reason\":\"x\"}"),
                 "Not voided: the change could not be recorded.\n");
    ltfx_fail_submit(1);
    CHECK_EQ_STR(t, failed("record_cash_count", "{\"total\":1}"), "Not recorded: the change could not be recorded.\n");
    ltfx_fail_submit(1);
    CHECK_EQ_STR(t, failed("book_till_cash", "{\"date\":\"2026-12-05\"}"),
                 "Not added: the change could not be recorded.\n");
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_entries, 1);
    CHECK_EQ_U64(t, ltfx_ctx()->ledger->n_counts, 0);
}

static void t_other_rejections_of_an_entry_give_their_code(ctest_t *t) {
    CHECK(t, open_ledger());
    ltfx_forge_rejection(LEDGER_ADD_ENTRY, LEDGER_REJECT_BAD_FIELD);
    CHECK_EQ_STR(t, failed("add_cash_entry", add_args),
                 "Refused: the entry is not valid (reason 1); nothing changed.\n");
    ltfx_forge_rejection(LEDGER_ADD_ENTRY, LEDGER_REJECT_BAD_NIGHT);
    CHECK_EQ_STR(t, failed("add_cash_entry", add_args),
                 "Refused: the entry is not valid (reason 2); nothing changed.\n");
    ltfx_forge_rejection(LEDGER_ADD_ENTRY, LEDGER_REJECT_TEXTS_FULL);
    CHECK_EQ_STR(t, failed("add_cash_entry", add_args),
                 "Refused: the cash ledger's text space is full; give a shorter note or counterparty. Nothing "
                 "changed.\n");
    ltfx_forge_rejection(LEDGER_ADD_ENTRY, LEDGER_REJECT_FULL);
    CHECK_EQ_STR(t, failed("add_cash_entry", add_args),
                 "Refused: the cash ledger is full (6144 entries); nothing changed.\n");
    ltfx_forge_rejection(LEDGER_ADD_ENTRY, LEDGER_REJECT_TEXTS_FULL);
    CHECK_EQ_STR(t, failed("book_till_cash", "{\"date\":\"2026-12-05\"}"),
                 "Refused: the cash ledger's text space is full; give a shorter note or counterparty. Nothing "
                 "changed.\n");
}

static void t_other_rejections_of_a_void_or_a_count_give_their_code(ctest_t *t) {
    CHECK(t, open_ledger());
    ltfx_forge_rejection(LEDGER_VOID_ENTRY, LEDGER_REJECT_BAD_FIELD);
    CHECK_EQ_STR(t, failed("void_cash_entry", "{\"entry_id\":1,\"reason\":\"x\"}"),
                 "Refused: the void is not valid (reason 1); nothing changed.\n");
    ltfx_forge_rejection(LEDGER_VOID_ENTRY, LEDGER_REJECT_TEXTS_FULL);
    CHECK_EQ_STR(t, failed("void_cash_entry", "{\"entry_id\":1,\"reason\":\"x\"}"),
                 "Refused: the cash ledger's text space is full; give a shorter reason. Nothing changed.\n");
    ltfx_forge_rejection(LEDGER_RECORD_COUNT, LEDGER_REJECT_BAD_FIELD);
    CHECK_EQ_STR(t, failed("record_cash_count", "{\"total\":1}"),
                 "Refused: the count is not valid (reason 1); nothing changed.\n");
    ltfx_forge_rejection(LEDGER_RECORD_COUNT, LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_STR(t, failed("record_cash_count", "{\"total\":1}"),
                 "Refused: the count is not valid (reason 3); nothing changed.\n");
    ltfx_forge_rejection(LEDGER_RECORD_COUNT, LEDGER_REJECT_TEXTS_FULL);
    CHECK_EQ_STR(t, failed("record_cash_count", "{\"total\":1,\"note\":\"n\"}"),
                 "Refused: the cash ledger's text space is full; record the count without a note. Nothing changed.\n");
}

static void t_a_part_refused_mid_note_leaves_the_entry_marked(ctest_t *t) {
    const char *text;
    size_t mark;
    CHECK(t, open_ledger());
    strcpy(g_args, "{\"direction\":\"out\",\"amount\":5,\"counterparty\":\"Shop\",\"note\":\"");
    strcat(g_args, ltfx_repeat("tape ", 40));
    strcat(g_args, "\"}");
    mark = ltfx_log_size();
    ltfx_fail_submit(3);
    text = ltfx_ok("add_cash_entry", g_args);
    CHECK_EQ_STR(t, ltfx_line(text, 1), "2026-12-06 entry 2: out 5.00 | expense/operations | Shop | balance 95.00 | by "
                                        "Ana Petrova 2026-12-06 18:00 | note incomplete");
    CHECK_EQ_STR(t, ltfx_line(text, 2), "Warning: the note was not recorded completely; the entry stands and shows "
                                        "\"note incomplete\".");
    CHECK_EQ_STR(t, ltfx_line(text, 3), "Book balance now: 95.00 EUR.");
    CHECK_EQ_STR(t, ltfx_log_types(mark), "entry_added text_set");
}

static void t_a_count_note_refused_mid_way_is_warned_about(ctest_t *t) {
    const char *text;
    CHECK(t, open_ledger());
    strcpy(g_args, "{\"total\":100,\"note\":\"");
    strcat(g_args, ltfx_repeat("coins ", 30));
    strcat(g_args, "\"}");
    ltfx_fail_submit(2);
    text = ltfx_ok("record_cash_count", g_args);
    CHECK(t, strstr(text, "(exact) | by Ana Petrova 2026-12-06 18:00 | note incomplete\n") != NULL);
    CHECK(t, strstr(text, "\nWarning: the note was not recorded completely;") != NULL);
}

static bool context_zero(void) {
    static const ledgertool_ctx_t zero;
    return memcmp(ltfx_ctx(), &zero, sizeof zero) == 0;
}

static void t_bind_needs_every_slice_and_a_caller(ctest_t *t) {
    const uint8_t slices[] = {LEDGER_SLICE, LEDGER_TEXTS_SLICE, SALES_SLICE, CLUB_SLICE_PEOPLE};
    club_env_t env;
    size_t at;
    CHECK(t, open_ledger());
    for (at = 0; at < sizeof slices; at++) {
        CHECK(t, !ltfx_bind_without(slices[at]));
        CHECK(t, context_zero());
    }
    memset(&env, 0, sizeof env);
    CHECK(t, !ledgertool_toolset.bind(ltfx_ctx(), &env));
    CHECK(t, context_zero());
    CHECK(t, !ledgertool_toolset.bind(ltfx_ctx(), NULL));
    CHECK(t, !ledgertool_toolset.bind(NULL, &env));
    CHECK(t, ltfx_bind_without(LTFX_NO_SLICE));
    CHECK(t, strncmp(ltfx_ok("get_cash_balance", NULL), "Book balance now: 100.00 EUR;", 29) == 0);
}

static void t_a_tool_without_text_or_flag_storage_fails(ctest_t *t) {
    bool is_error = false;
    size_t at;
    CHECK(t, open_ledger());
    for (at = 0; at < ledgertool_toolset.n_tools; at++) {
        CHECK(t, !ledgertool_toolset.tools[at].call(ltfx_ctx(), NULL, NULL, &is_error));
    }
}

static void t_the_warning_starts_below_ten_percent_free(ctest_t *t) {
    static const char warning[] = "Warning: the cash ledger is nearly full: room for 6143 more entries, 51 counts, 512 "
                                  "voids and 1048558 bytes of text.\n";
    size_t at;
    CHECK(t, open_ledger());
    for (at = 0; at < 459; at++) CHECK(t, ltfx_count("2026-12-06", 10000, false, NULL) != 0);
    CHECK(t, strstr(ltfx_ok("get_cash_balance", "{}"), "Warning:") == NULL);
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":100}"), "Warning:") == NULL);
    CHECK(t, strstr(ltfx_ok("record_cash_count", "{\"total\":100}"), warning) != NULL);
    CHECK(t, strstr(ltfx_ok("get_cash_balance", "{}"), warning) != NULL);
    CHECK(t, strstr(ltfx_ok("list_cash_ledger", "{}"), "Warning:") == NULL);
}

CTEST_SUITE("ledgertool_fake",
            {"a_submit_that_fails_is_reported_as_not_recorded", t_a_submit_that_fails_is_reported_as_not_recorded},
            {"other_rejections_of_an_entry_give_their_code", t_other_rejections_of_an_entry_give_their_code},
            {"other_rejections_of_a_void_or_a_count_give_their_code",
             t_other_rejections_of_a_void_or_a_count_give_their_code},
            {"a_part_refused_mid_note_leaves_the_entry_marked", t_a_part_refused_mid_note_leaves_the_entry_marked},
            {"a_count_note_refused_mid_way_is_warned_about", t_a_count_note_refused_mid_way_is_warned_about},
            {"bind_needs_every_slice_and_a_caller", t_bind_needs_every_slice_and_a_caller},
            {"a_tool_without_text_or_flag_storage_fails", t_a_tool_without_text_or_flag_storage_fails},
            {"the_warning_starts_below_ten_percent_free", t_the_warning_starts_below_ten_percent_free})
