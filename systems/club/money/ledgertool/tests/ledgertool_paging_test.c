#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

enum { ENTRIES = 60, COUNTS = 40, NIGHTS = 366, NOTE_BYTES = 700, BUDGET = 24000, IDS_CAP = 512 };

static uint32_t g_ids[IDS_CAP];
static size_t g_n_ids;
static char g_args[2048];
static char g_page[32768];

static char g_number_text[512];

static const char *numbered(const char *before, long number, const char *after) {
    core_buf_t out;
    if (!core_buf_init(&out, g_number_text, sizeof g_number_text)) return "";
    core_buf_put_str(&out, core_str_from_cstr(before));
    core_buf_put_u64(&out, (uint64_t)number);
    core_buf_put_str(&out, core_str_from_cstr(after));
    return core_buf_cstr(&out);
}

static bool open_entries(size_t n) {
    size_t at;
    if (!ltfx_open(ltfx_local("2026-12-06", 18, 0))) return false;
    for (at = 0; at < n; at++) {
        ledger_entry_t entry = ltfx_entry("2026-12-01", at % 2 ? LEDGER_OUT : LEDGER_IN,
                                          at % 2 ? LEDGER_KIND_EXPENSE : LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS,
                                          (int32_t)(1000 + at * 7));
        if (ltfx_add(&entry, "Shop", ltfx_repeat("n", NOTE_BYTES)) != at + 1u) return false;
    }
    return true;
}

static long next_offset(const char *text) {
    const char *found = strstr(text, "; call again with offset ");
    return found == NULL ? -1 : strtol(found + 25, NULL, 10);
}

static void collect(const char *text, const char *marker) {
    const char *at = text;
    size_t marker_len = strlen(marker);
    while ((at = strstr(at, marker)) != NULL && g_n_ids < IDS_CAP) {
        g_ids[g_n_ids++] = (uint32_t)strtoul(at + marker_len, NULL, 10);
        at += marker_len;
    }
}

static bool in_order(size_t n) {
    size_t at;
    if (g_n_ids != n) return false;
    for (at = 0; at < n; at++) {
        if (g_ids[at] != at + 1u) return false;
    }
    return true;
}

static bool page_fits(const char *text) {
    size_t len = strlen(text);
    return len > 0 && len <= BUDGET && text[len - 1u] == '\n';
}

static const char *ledger_page(long offset) {
    strcpy(g_args, numbered("{\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-01\",\"offset\":", offset, "}"));
    strcpy(g_page, ltfx_ok("list_cash_ledger", g_args));
    return g_page;
}

static void t_a_long_ledger_is_cut_at_the_budget_and_continued_exactly(ctest_t *t) {
    long offset = 0;
    size_t pages = 0;
    CHECK(t, open_entries(ENTRIES));
    g_n_ids = 0;
    while (offset >= 0 && pages < 10) {
        const char *text = ledger_page(offset);
        CHECK(t, page_fits(text));
        CHECK(t, strncmp(text, "60 lines in the cash ledger from 2026-12-01 to 2026-12-01.", 58) == 0);
        CHECK(t, strstr(text, "\nBook balance after 2026-12-01: ") != NULL);
        collect(text, "2026-12-01 entry ");
        offset = next_offset(text);
        if (offset >= 0) CHECK(t, strlen(text) > BUDGET - 2000);
        pages++;
    }
    CHECK(t, pages >= 2);
    CHECK(t, in_order(ENTRIES));
}

static void t_the_cut_line_says_how_many_lines_remain(ctest_t *t) {
    static char expected[256];
    const char *text;
    long shown;
    CHECK(t, open_entries(ENTRIES));
    text = ledger_page(0);
    shown = next_offset(text);
    CHECK(t, shown > 0);
    strcpy(expected, numbered("", ENTRIES - shown, " more lines not shown; call again with offset "));
    strcat(expected, numbered("", shown, " to see them."));
    CHECK(t, strstr(text, expected) != NULL);
    CHECK(t, strstr(text, " to see them.\nBook balance after 2026-12-01: ") != NULL);
    CHECK(t, open_entries((size_t)shown + 1u));
    strcpy(expected, numbered("\n1 more line not shown; call again with offset ", shown, " to see them.\n"));
    CHECK(t, strstr(ledger_page(0), expected) != NULL);
}

static void t_an_offset_past_the_end_shows_no_lines_and_no_cut_line(ctest_t *t) {
    CHECK(t, open_entries(3));
    CHECK_EQ_STR(t, ledger_page(3), "3 lines in the cash ledger from 2026-12-01 to 2026-12-01. Amounts in EUR. Book "
                                    "balance before 2026-12-01: 0.00.\nBook balance after 2026-12-01: 10.07.\n");
    CHECK_EQ_STR(t, ledger_page(6656), "3 lines in the cash ledger from 2026-12-01 to 2026-12-01. Amounts in EUR. "
                                       "Book balance before 2026-12-01: 0.00.\nBook balance after 2026-12-01: "
                                       "10.07.\n");
    CHECK(t, strstr(ledger_page(2), "2026-12-01 entry 3: in 10.14 |") != NULL);
}

static int64_t cents_at(const char *text) {
    int64_t sign = *text == '-' ? -1 : 1, euros = 0;
    if (*text == '-') text++;
    while (*text >= '0' && *text <= '9') euros = euros * 10 + (*text++ - '0');
    return sign * (euros * 100 + (text[1] - '0') * 10 + (text[2] - '0'));
}

static int64_t moves_on(const char *text, int64_t *last_balance) {
    int64_t moved = 0;
    const char *at = text;
    while ((at = strstr(at, "2026-12-01 entry ")) != NULL) {
        const char *head = strstr(at, ": ");
        moved += strncmp(head, ": in ", 5) == 0 ? cents_at(head + 5) : -cents_at(head + 6);
        *last_balance = cents_at(strstr(at, "| balance ") + 10);
        at = head;
    }
    return moved;
}

static void t_the_pages_add_up_to_the_closing_balance(ctest_t *t) {
    int64_t moved = 0, last_balance = 0, closing;
    long offset = 0;
    CHECK(t, open_entries(ENTRIES));
    while (offset >= 0) {
        const char *text = ledger_page(offset);
        moved += moves_on(text, &last_balance);
        CHECK_EQ_I64(t, last_balance, moved);
        offset = next_offset(text);
    }
    closing = cents_at(strstr(g_page, "Book balance after 2026-12-01: ") + 31);
    CHECK_EQ_I64(t, closing, moved);
    CHECK_EQ_I64(t, closing, ledger_balance(ltfx_ctx()->ledger));
}

static bool open_counts(void) {
    size_t at;
    if (!ltfx_open(ltfx_local("2026-12-06", 18, 0))) return false;
    for (at = 0; at < COUNTS; at++) {
        bool is_error = true;
        strcpy(g_args, "{\"date\":\"2026-12-02\",\"total\":0,\"note\":\"");
        strcat(g_args, ltfx_repeat("c", NOTE_BYTES));
        strcat(g_args, "\"}");
        ltfx_call("record_cash_count", g_args, &is_error);
        if (is_error) return false;
    }
    return true;
}

static void t_a_long_counts_list_is_cut_and_continued(ctest_t *t) {
    long offset = 0;
    size_t pages = 0;
    CHECK(t, open_counts());
    g_n_ids = 0;
    while (offset >= 0 && pages < 10) {
        const char *text;
        strcpy(g_args, numbered("{\"from_date\":\"2026-12-01\",\"offset\":", offset, "}"));
        text = ltfx_ok("list_cash_counts", g_args);
        CHECK(t, page_fits(text));
        CHECK(t, strncmp(text, "40 counts from 2026-12-01 to 2026-12-06. Amounts in EUR.\n", 57) == 0);
        collect(text, "2026-12-02 count ");
        offset = next_offset(text);
        if (offset >= 0) CHECK(t, strstr(text, " more counts not shown; call again with offset ") != NULL);
        pages++;
    }
    CHECK(t, pages >= 2);
    CHECK(t, in_order(COUNTS));
    CHECK_EQ_STR(t, ltfx_ok("list_cash_counts", "{\"from_date\":\"2026-12-01\",\"offset\":40}"),
                 "40 counts from 2026-12-01 to 2026-12-06. Amounts in EUR.\n");
}

static bool open_nights(void) {
    int32_t first = ltfx_night("2025-12-01"), night;
    if (!ltfx_open(ltfx_local("2026-12-06", 18, 0))) return false;
    for (night = first; night < first + NIGHTS; night++) {
        ledger_entry_t entry =
            ltfx_entry("2025-12-01", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 1000);
        entry.recorded_utc += (int64_t)(night - first) * 86400;
        entry.night = night;
        entry.till = LEDGER_TILL_DOOR;
        if (ltfx_add(&entry, "Door till", NULL) == 0) return false;
    }
    return true;
}

static size_t night_lines(const char *text) {
    size_t lines = 0;
    const char *at = text;
    while ((at = strstr(at, " | POS cash 0.00 | booked 10.00 | difference +10.00\n")) != NULL) {
        lines++;
        at++;
    }
    return lines;
}

static void t_a_long_till_list_is_cut_after_a_whole_night(ctest_t *t) {
    static const char closing[] = "POS cash 0.00 on 366 nights; till cash booked on those nights 3660.00; difference "
                                  "+3660.00; 0 nights not booked.\n";
    size_t total = 0;
    long offset = 0;
    CHECK(t, open_nights());
    while (offset >= 0) {
        const char *text;
        strcpy(g_args, numbered("{\"from_date\":\"2025-12-01\",\"to_date\":\"2026-12-01\",\"offset\":", offset, "}"));
        text = ltfx_ok("get_cash_summary", g_args);
        CHECK(t, page_fits(text));
        CHECK(t, strcmp(text + strlen(text) - strlen(closing), closing) == 0);
        total += night_lines(text);
        offset = next_offset(text);
        if (offset >= 0) CHECK(t, strstr(text, " more nights not shown; call again with offset ") != NULL);
        if (offset >= 0) CHECK_EQ_U64(t, (uint64_t)offset, night_lines(text) + (total - night_lines(text)));
    }
    CHECK_EQ_U64(t, total, NIGHTS);
}

CTEST_SUITE("ledgertool_paging",
            {"a_long_ledger_is_cut_at_the_budget_and_continued_exactly",
             t_a_long_ledger_is_cut_at_the_budget_and_continued_exactly},
            {"the_cut_line_says_how_many_lines_remain", t_the_cut_line_says_how_many_lines_remain},
            {"an_offset_past_the_end_shows_no_lines_and_no_cut_line",
             t_an_offset_past_the_end_shows_no_lines_and_no_cut_line},
            {"the_pages_add_up_to_the_closing_balance", t_the_pages_add_up_to_the_closing_balance},
            {"a_long_counts_list_is_cut_and_continued", t_a_long_counts_list_is_cut_and_continued},
            {"a_long_till_list_is_cut_after_a_whole_night", t_a_long_till_list_is_cut_after_a_whole_night})
