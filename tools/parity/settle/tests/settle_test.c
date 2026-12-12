#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/settle/settle.h"

static settle_table table;
static char entries_room[8192];
static char leftovers_room[8192];

static const char settles[] = "settles walk 1795428000:1795428000 1795428001:1795428004 1795514401:1795514401 boot:1795428000:1795427940:1795427950 zone:7200";

static bool explained(const char *old_line, const char *new_line, settle_why *why) {
    return settle_table_read(core_str_from_cstr(settles), &table) &&
           settle_explain(&table, core_str_from_cstr(old_line), core_str_from_cstr(new_line), why);
}

static void t_a_stamp_moved_to_the_settle_end_is_explained(ctest_t *test) {
    settle_why match;
    CHECK(test, explained("change at=1795428001 by=1", "change at=1795428004 by=1", &match));
    CHECK_EQ_U64(test, match.moved.case_s, 1795428001u);
    CHECK_EQ_U64(test, match.moved.landed_s, 1795428004u);
}

static void t_a_stamp_that_follows_a_moved_one_is_explained(ctest_t *test) {
    settle_why match;
    CHECK(test, explained("raise at=1795428003 made=1795428001", "raise at=1795428006 made=1795428004", &match));
    CHECK(test, explained("tick us=1795428002500000", "tick us=1795428005500000", &match));
}

static void t_a_stamp_moved_by_another_amount_is_not_explained(ctest_t *test) {
    settle_why match;
    CHECK(test, !explained("change at=1795428001", "change at=1795428005", &match));
    CHECK(test, !explained("change at=1795428001", "change at=1795428000", &match));
    CHECK(test, !explained("change at=1795514401", "change at=1795514404", &match));
    CHECK(test, !explained("change at=1795427999", "change at=1795428002", &match));
}

static void t_a_line_that_differs_otherwise_is_not_explained(ctest_t *test) {
    settle_why match;
    CHECK(test, !explained("change at=1795428001 by=1", "change at=1795428004 by=2", &match));
    CHECK(test, !explained("change at=1795428001 note=a", "change at=1795428004 note=b", &match));
    CHECK(test, !explained("change at=1795428001", "change at=1795428001", &match));
    CHECK(test, !explained("count 41", "count 44", &match));
    CHECK(test, !explained("change at=1795428001", "change at=1795428004 more", &match));
}

static const char log_text[] =
    "{\"id\":\"kit/one\"}\n"
    "settles walk 1795428000:1795428000 1795428001:1795428004\n"
    "dump line 7 (feedback.change): differs\n"
    "old: feedback.change at=1795428001\n"
    "new: feedback.change at=1795428004\n"
    "step 3: differs\n"
    "old: 3 0 Done at 2026-11-20 10:00:01.\n"
    "new: 3 0 Done at 2026-11-20 10:00:04.\n"
    "fail: 2 differing, 9 equal, 0 accepted\n";

static void t_the_program_writes_entries_and_lists_leftovers(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK(test, core_buf_init(&entries, entries_room, sizeof entries_room));
    CHECK(test, core_buf_init(&leftovers, leftovers_room, sizeof leftovers_room));
    CHECK_EQ_I64(test, settle_program(core_str_from_cstr(log_text), &table, &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_STR(test, core_buf_cstr(&entries),
                 "# settle 1795428001 to 1795428004\ncase walk dump feedback.change\n"
                 "old feedback.change at=1795428001\nnew feedback.change at=1795428004\n");
    CHECK_EQ_STR(test, core_buf_cstr(&leftovers),
                 "case walk step 3: unexplained\nold: 3 0 Done at 2026-11-20 10:00:01.\nnew: 3 0 Done at 2026-11-20 10:00:04.\n");
}

static void t_a_difference_before_any_settle_table_is_a_leftover(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    const char text[] = "dump line 1 (x): differs\nold: x at=1795428001\nnew: x at=1795428004\n";
    CHECK(test, core_buf_init(&entries, entries_room, sizeof entries_room));
    CHECK(test, core_buf_init(&leftovers, leftovers_room, sizeof leftovers_room));
    CHECK_EQ_I64(test, settle_program(core_str_from_cstr(text), &table, &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_U64(test, core_buf_len(&entries), 0);
}

static void t_a_record_of_the_start_rest_moved_by_the_boot_lead_is_explained(ctest_t *test) {
    settle_why match;
    CHECK(test, explained("notify raised=1795428000 title=x", "notify raised=1795427940 title=x", &match));
    CHECK(test, match.booted && !match.forward);
    CHECK_EQ_U64(test, match.lead.boot_s, 1795427940u);
    CHECK_EQ_U64(test, match.lead.rest_s, 1795427950u);
    CHECK(test, explained("notify raised=1795428010", "notify raised=1795427950", &match));
}

static void t_a_boot_lead_stamp_outside_the_rest_or_shifted_otherwise_is_not(ctest_t *test) {
    settle_why match;
    CHECK(test, !explained("notify raised=1795428011", "notify raised=1795427951", &match));
    CHECK(test, !explained("notify raised=1795428000", "notify raised=1795427941", &match));
    CHECK(test, !explained("notify raised=1795427999", "notify raised=1795427939", &match));
    CHECK(test, !explained("notify raised=1795428000 n=1", "notify raised=1795427940 n=2", &match));
}

static void t_a_formatted_minute_moved_by_the_boot_lead_is_explained(ctest_t *test) {
    settle_why match;
    CHECK(test, explained("pos: last failure 2026-11-23 12:00: off; idle.", "pos: last failure 2026-11-23 11:59: off; idle.", &match));
    CHECK(test, match.booted && !match.forward);
    CHECK_EQ_U64(test, match.lead.boot_s, 1795427940u);
    CHECK(test, explained("at 2026-11-23 12:00", "at 2026-11-23 11:59", &match));
}

static void t_a_formatted_minute_one_minute_beyond_the_shift_is_not(ctest_t *test) {
    settle_why match;
    CHECK(test, !explained("pos: last failure 2026-11-23 12:01: off;", "pos: last failure 2026-11-23 11:59: off;", &match));
    CHECK(test, !explained("pos: last failure 2026-11-23 11:59: off;", "pos: last failure 2026-11-23 11:59: off;", &match));
}

static void t_a_formatted_minute_outside_the_boot_rest_is_not(ctest_t *test) {
    settle_why match;
    static settle_table utc_table;
    CHECK(test, !explained("pos: last failure 2026-11-23 11:59: off;", "pos: last failure 2026-11-23 11:58: off;", &match));
    CHECK(test, !explained("pos: last failure 2026-11-23 12:01: off;", "pos: last failure 2026-11-23 12:00: off;", &match));
    CHECK(test, !explained("pos: last failure 2026-11-23 10:00: off;", "pos: last failure 2026-11-23 09:59: off;", &match));
    CHECK(test, !explained("at 2026-11-23 12:00:20", "at 2026-11-23 11:59:20", &match));
    CHECK(test, settle_table_read(core_str_from_cstr("settles walk boot:1795428000:1795427940:1795427950"), &utc_table));
    CHECK(test, !settle_explain(&utc_table, core_str_from_cstr("at 2026-11-23 12:00"), core_str_from_cstr("at 2026-11-23 11:59"), &match));
    CHECK(test, !settle_table_read(core_str_from_cstr("settles walk zone:7200 zone:0"), &utc_table));
}

static settle_shift offset_of(const char *old_line, const char *new_line, int64_t *offset) {
    return settle_offset(core_str_from_cstr(old_line), core_str_from_cstr(new_line), offset);
}

static void t_formatted_times_give_one_offset(ctest_t *test) {
    int64_t offset = 0;
    CHECK_EQ_I64(test, offset_of("to=2026-01-01T02:30:24&from=2025-12-31T12:00:00", "to=2026-01-01T02:30:26&from=2025-12-31T12:00:00", &offset),
                 SETTLE_SHIFTED);
    CHECK_EQ_I64(test, offset, 2000000);
    CHECK_EQ_I64(test, offset_of("From=2025-12-25%2002%3A00%3A13&x=1", "From=2025-12-25%2002%3A00%3A18&x=1", &offset), SETTLE_SHIFTED);
    CHECK_EQ_I64(test, offset, 5000000);
    CHECK_EQ_I64(test, offset_of("at 2026-01-31 23:59:59", "at 2026-02-01 00:00:01", &offset), SETTLE_SHIFTED);
    CHECK_EQ_I64(test, offset, 2000000);
    CHECK_EQ_I64(test, offset_of("to=2026-01-01T02:30:24 at=1767225024", "to=2026-01-01T02:30:20 at=1767225020", &offset), SETTLE_SHIFTED);
    CHECK_EQ_I64(test, offset, -4000000);
    CHECK_EQ_I64(test, offset_of("to=2026-01-01T02:30:24 at=1767225024", "to=2026-01-01T02:30:26 at=1767225027", &offset), SETTLE_OTHER);
    CHECK_EQ_I64(test, offset_of("x 200 to=2026-01-01T02:30:24", "x 429 to=2026-01-01T02:30:24", &offset), SETTLE_OTHER);
    CHECK_EQ_I64(test, offset_of("x 200 to=2026-01-01T02:30:24", "x 200 to=2026-01-01T02:30:24", &offset), SETTLE_SAME);
    CHECK_EQ_I64(test, offset_of("to=2026-01-01T02:30:24", "to=2026-01-01 02:30:24", &offset), SETTLE_OTHER);
}

static settle_exit run_log(const char *text, core_buf_t *entries, core_buf_t *leftovers) {
    if (!core_buf_init(entries, entries_room, sizeof entries_room) || !core_buf_init(leftovers, leftovers_room, sizeof leftovers_room)) {
        return SETTLE_EXIT_ERROR;
    }
    return settle_program(core_str_from_cstr(text), &table, entries, leftovers);
}

static const char shifted_log[] =
    "settles viva 1767225000:1767225000\n"
    "dump line 4 (exchange): differs\n"
    "old: exchange viva api.transactions 200 GET /t?to=2026-01-01T02:30:24\n"
    "new: exchange viva api.transactions 200 GET /t?to=2026-01-01T02:30:26\n"
    "dump line 5 (exchange): differs\n"
    "old: exchange viva search 200 POST /s {\"DateTo\":\"2026-01-01T02:30:24+02:00\"}\n"
    "new: exchange viva search 200 POST /s {\"DateTo\":\"2026-01-01T02:30:26+02:00\"}\n"
    "fail: 2 differing, 3 equal, 0 accepted\n";

static void t_a_poll_series_shifted_by_one_offset_is_explained(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK_EQ_I64(test, run_log(shifted_log, &entries, &leftovers), SETTLE_EXIT_EXPLAINED);
    CHECK_EQ_STR(test, core_buf_cstr(&entries),
                 "# poll viva viva api.transactions offset 2000000 us\n# poll viva viva search offset 2000000 us\n"
                 "case viva dump exchange\nold exchange viva api.transactions 200 GET /t?to=2026-01-01T02:30:24\n"
                 "new exchange viva api.transactions 200 GET /t?to=2026-01-01T02:30:26\n"
                 "case viva dump exchange\nold exchange viva search 200 POST /s {\"DateTo\":\"2026-01-01T02:30:24+02:00\"}\n"
                 "new exchange viva search 200 POST /s {\"DateTo\":\"2026-01-01T02:30:26+02:00\"}\n");
    CHECK_EQ_U64(test, core_buf_len(&leftovers), 0);
}

static const char reads_log[] =
    "settles mix 1767225000:1767225000\n"
    "dump line 2 (exchange): differs\nold: exchange viva api.wallets 200 GET /w\nnew: exchange icash list 200 GET /l\n"
    "dump line 3 (exchange): differs\nold: exchange icash list 200 GET /l\nnew: exchange viva api.wallets 200 GET /w\n";

static const char writes_log[] =
    "settles mix 1767225000:1767225000\n"
    "dump line 2 (exchange): differs\nold: exchange viva api.wallets 200 GET /w\nnew: exchange icash list 200 POST /l\n"
    "dump line 3 (exchange): differs\nold: exchange icash list 200 POST /l\nnew: exchange viva api.wallets 200 GET /w\n";

static void t_a_reorder_across_services_is_explained_only_between_reads(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK_EQ_I64(test, run_log(reads_log, &entries, &leftovers), SETTLE_EXIT_EXPLAINED);
    CHECK(test, strstr(core_buf_cstr(&entries), "old exchange viva api.wallets 200 GET /w\nnew exchange icash list 200 GET /l\n") != NULL);
    CHECK_EQ_I64(test, run_log(writes_log, &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_U64(test, core_buf_len(&entries), 0);
    CHECK(test, strstr(core_buf_cstr(&leftovers), "case mix dump exchange: unexplained\n") != NULL);
}

static const char two_offsets_log[] =
    "settles viva 1767225000:1767225000\n"
    "dump line 4 (exchange): differs\n"
    "old: exchange viva api.transactions 200 GET /t?to=2026-01-01T02:30:24\n"
    "new: exchange viva api.transactions 200 GET /t?to=2026-01-01T02:30:26\n"
    "dump line 5 (exchange): differs\n"
    "old: exchange viva api.transactions 200 GET /t?to=2026-01-01T02:31:24\n"
    "new: exchange viva api.transactions 200 GET /t?to=2026-01-01T02:31:27\n";

static void t_a_poll_series_with_two_offsets_is_a_leftover(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK_EQ_I64(test, run_log(two_offsets_log, &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_U64(test, core_buf_len(&entries), 0);
}

static const char edge_log[] =
    "settles edge 1767225000:1767225000\n"
    "dump line 1 (exchange): differs\n"
    "old: exchange viva api.transactions 200 GET /t?to=2026-01-01T02:30:24\n"
    "new: exchange viva api.transactions 200 GET /t?to=2026-01-01T02:30:22\n"
    "dump line 2 (exchange): differs\n"
    "old none\n"
    "new: exchange viva api.transactions 200 GET /t?to=2026-01-01T02:31:22\n";

static void t_an_extra_poll_at_the_edge_is_a_poll_edge_entry(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK_EQ_I64(test, run_log(edge_log, &entries, &leftovers), SETTLE_EXIT_EXPLAINED);
    CHECK(test, strstr(core_buf_cstr(&entries), "# poll edge viva api.transactions offset -2000000 us\n") != NULL);
    CHECK(test, strstr(core_buf_cstr(&entries), "case edge dump exchange poll-edge\nold none\n"
                                                 "new exchange viva api.transactions 200 GET /t?to=2026-01-01T02:31:22\n") != NULL);
    CHECK_EQ_U64(test, core_buf_len(&leftovers), 0);
}

static const char two_series_log[] =
    "settles lists 1767225600:1767225600\n"
    "dump line 7 (exchange): differs\n"
    "old: exchange icash list.normal 200 POST /list from=2025-12-25%2002%3A00%3A13&s=n\n"
    "new: exchange icash list.normal 200 POST /list from=2025-12-25%2002%3A00%3A18&s=n\n"
    "dump line 8 (exchange): differs\n"
    "old: exchange icash list.deleted 200 POST /list from=2025-12-31%2002%3A00%3A14&s=d\n"
    "new: exchange icash list.deleted 200 POST /list from=2025-12-31%2002%3A00%3A20&s=d\n";

static void t_two_calls_of_one_service_are_two_series(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK_EQ_I64(test, run_log(two_series_log, &entries, &leftovers), SETTLE_EXIT_EXPLAINED);
    CHECK(test, strstr(core_buf_cstr(&entries), "# poll lists icash list.normal offset 5000000 us\n"
                                                 "# poll lists icash list.deleted offset 6000000 us\n") != NULL);
}

static const char cut_head[] =
    "settles cut 1767225600:1767225600 restart:1767225630\n"
    "dump line 1 (exchange): differs\n"
    "old: exchange icash login 200 POST /login a=1\n"
    "new: exchange icash login 0 POST /login a=1\n"
    "dump line 2 (exchange): differs\n"
    "old: exchange icash groups 200 POST /groups a=1\n";

static const char cut_retried[] = "new: exchange icash login 200 POST /login a=1\n"
                                  "dump line 3: differs\nold none\nnew: exchange icash groups 200 POST /groups a=1\n";
static const char cut_not_retried[] = "new: exchange icash groups 200 POST /groups a=1\n"
                                      "dump line 3: differs\nold none\nnew: exchange icash items 200 POST /items a=1\n";
static const char cut_retried_otherwise[] = "new: exchange icash login 200 POST /login2 a=1\n"
                                            "dump line 3: differs\nold none\nnew: exchange icash groups 200 POST /groups a=1\n";
static const char other_leftover[] = "dump line 9 (people): differs\nold: people 1 a\nnew: people 1 b\n";

static char cut_room[1024];

static settle_exit run_cut(const char *tail, const char *after, core_buf_t *entries, core_buf_t *leftovers) {
    core_buf_t log;
    if (!core_buf_init(&log, cut_room, sizeof cut_room)) return SETTLE_EXIT_ERROR;
    core_buf_put_str(&log, core_str_from_cstr(cut_head));
    core_buf_put_str(&log, core_str_from_cstr(tail));
    core_buf_put_str(&log, core_str_from_cstr(after));
    return run_log(core_buf_cstr(&log), entries, leftovers);
}

static void t_a_restart_cut_retried_alike_is_explained(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK_EQ_I64(test, run_cut(cut_retried, "", &entries, &leftovers), SETTLE_EXIT_EXPLAINED);
    CHECK(test, strstr(core_buf_cstr(&entries),
                       "# restart cut cut icash login cut at the restart and retried with the same method and path\n"
                       "case cut dump exchange restart-cut\nold exchange icash login 200 POST /login a=1\n"
                       "new exchange icash login 0 POST /login a=1\n") != NULL);
    CHECK(test, strstr(core_buf_cstr(&entries), "case cut dump exchange restart-cut\nold none\n"
                                                 "new exchange icash groups 200 POST /groups a=1\n") != NULL);
    CHECK_EQ_U64(test, core_buf_len(&leftovers), 0);
}

static void t_a_restart_cut_not_retried_or_retried_otherwise_is_not(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK_EQ_I64(test, run_cut(cut_not_retried, "", &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_U64(test, core_buf_len(&entries), 0);
    CHECK_EQ_I64(test, run_cut(cut_retried_otherwise, "", &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_U64(test, core_buf_len(&entries), 0);
    CHECK(test, strstr(core_buf_cstr(&leftovers), "case cut dump exchange: unexplained\nold none\n") != NULL);
}

static void t_a_restart_cut_in_a_case_without_a_restart_is_not(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    char log[sizeof cut_head + sizeof cut_retried];
    const char *body = strchr(cut_head, '\n') + 1;
    CHECK(test, snprintf(log, sizeof log, "settles cut 1767225600:1767225600\n%s%s", body, cut_retried) > 0);
    CHECK_EQ_I64(test, run_log(log, &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_U64(test, core_buf_len(&entries), 0);
}

static void t_a_restart_cut_in_a_case_with_another_leftover_is_not(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK_EQ_I64(test, run_cut(cut_retried, other_leftover, &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK_EQ_U64(test, core_buf_len(&entries), 0);
    CHECK(test, strstr(core_buf_cstr(&leftovers), "case cut dump people: unexplained\n") != NULL);
    CHECK(test, strstr(core_buf_cstr(&leftovers), "case cut dump exchange: unexplained\n") != NULL);
}

static const char repeat_log[] =
    "settles d1-a 1767225620:1767225620\n"
    "step 6: differs\n"
    "old: 6 0 website: last successful pull 2026-01-01 02:01; last failure 2026-01-01 02:00: no.\\nviva: idle.\n"
    "new: 6 0 website: last successful pull 2026-01-01 02:00; last failure 2026-01-01 02:01: no.\\nviva: idle.\n"
    "dump line 35 (exchange): differs\n"
    "old: exchange d1 check 200 POST /q {c}\n"
    "new: exchange d1 query.select.changed 0 POST /q {k}\n"
    "dump line 36 (exchange): differs\n"
    "old: exchange d1 query.select.changed 200 POST /q {k}\n"
    "new: exchange d1 check 200 POST /q {c}\n"
    "dump line 37: differs\nold none\nnew: exchange d1 query.select.changed 200 POST /q {k}\n";

static void t_an_unanswered_repeat_is_one_entry_and_its_website_step(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    CHECK_EQ_I64(test, run_log(repeat_log, &entries, &leftovers), SETTLE_EXIT_EXPLAINED);
    static const char wanted[] = "case d1-a dump exchange unanswered-repeat 35\nold none\nnew exchange d1 query.select.changed 0 POST /q {k}\n";
    CHECK(test, strstr(core_buf_cstr(&entries), wanted) != NULL);
    CHECK(test, strstr(core_buf_cstr(&entries), "# unanswered-repeat d1-a step 6:") != NULL);
    CHECK(test, strstr(core_buf_cstr(&entries), "case d1-a step 6\n") != NULL);
    CHECK(test, strstr(core_buf_cstr(&entries), "dump line 36") == NULL);
}

static void t_a_website_step_without_a_repeat_stays_a_leftover(ctest_t *test) {
    core_buf_t entries;
    core_buf_t leftovers;
    const char *dump = strstr(repeat_log, "dump line 35");
    static char log[sizeof repeat_log];
    CHECK(test, dump != NULL);
    if (dump == NULL) return;
    memcpy(log, repeat_log, (size_t)(dump - repeat_log));
    log[dump - repeat_log] = 0;
    CHECK_EQ_I64(test, run_log(log, &entries, &leftovers), SETTLE_EXIT_LEFTOVERS);
    CHECK(test, strstr(core_buf_cstr(&leftovers), "case d1-a step 6: unexplained") != NULL);
    CHECK_EQ_U64(test, core_buf_len(&entries), 0);
}

CTEST_SUITE("settle", {"a_stamp_moved_to_the_settle_end_is_explained", t_a_stamp_moved_to_the_settle_end_is_explained},
            {"a_stamp_that_follows_a_moved_one_is_explained", t_a_stamp_that_follows_a_moved_one_is_explained},
            {"a_stamp_moved_by_another_amount_is_not_explained", t_a_stamp_moved_by_another_amount_is_not_explained},
            {"a_line_that_differs_otherwise_is_not_explained", t_a_line_that_differs_otherwise_is_not_explained},
            {"the_program_writes_entries_and_lists_leftovers", t_the_program_writes_entries_and_lists_leftovers},
            {"a_difference_before_any_settle_table_is_a_leftover", t_a_difference_before_any_settle_table_is_a_leftover},
            {"a_record_of_the_start_rest_moved_by_the_boot_lead_is_explained", t_a_record_of_the_start_rest_moved_by_the_boot_lead_is_explained},
            {"a_boot_lead_stamp_outside_the_rest_or_shifted_otherwise_is_not", t_a_boot_lead_stamp_outside_the_rest_or_shifted_otherwise_is_not},
            {"a_formatted_minute_moved_by_the_boot_lead_is_explained", t_a_formatted_minute_moved_by_the_boot_lead_is_explained},
            {"a_formatted_minute_one_minute_beyond_the_shift_is_not", t_a_formatted_minute_one_minute_beyond_the_shift_is_not},
            {"a_formatted_minute_outside_the_boot_rest_is_not", t_a_formatted_minute_outside_the_boot_rest_is_not},
            {"formatted_times_give_one_offset", t_formatted_times_give_one_offset},
            {"a_poll_series_shifted_by_one_offset_is_explained", t_a_poll_series_shifted_by_one_offset_is_explained},
            {"a_reorder_across_services_is_explained_only_between_reads", t_a_reorder_across_services_is_explained_only_between_reads},
            {"a_poll_series_with_two_offsets_is_a_leftover", t_a_poll_series_with_two_offsets_is_a_leftover},
            {"an_extra_poll_at_the_edge_is_a_poll_edge_entry", t_an_extra_poll_at_the_edge_is_a_poll_edge_entry},
            {"two_calls_of_one_service_are_two_series", t_two_calls_of_one_service_are_two_series},
            {"a_restart_cut_retried_alike_is_explained", t_a_restart_cut_retried_alike_is_explained},
            {"a_restart_cut_not_retried_or_retried_otherwise_is_not", t_a_restart_cut_not_retried_or_retried_otherwise_is_not},
            {"a_restart_cut_in_a_case_with_another_leftover_is_not", t_a_restart_cut_in_a_case_with_another_leftover_is_not},
            {"a_restart_cut_in_a_case_without_a_restart_is_not", t_a_restart_cut_in_a_case_without_a_restart_is_not},
            {"an_unanswered_repeat_is_one_entry_and_its_website_step", t_an_unanswered_repeat_is_one_entry_and_its_website_step},
            {"a_website_step_without_a_repeat_stays_a_leftover", t_a_website_step_without_a_repeat_stays_a_leftover})
