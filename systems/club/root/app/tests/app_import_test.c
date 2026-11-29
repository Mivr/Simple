#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/dlog/dlog.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/people/people/people.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"

static app_t g_app, g_again;
static app_replay_t g_replayed;
static app_import_t g_counts;
static unsigned char g_io[DLOG_REC_BYTES * 4];

static core_str_t name_of(const char *s) {
    return core_str_from_cstr(s);
}

static bool open_app(app_t *a) {
    return fx_access_log(a) && app_open(a, fx_fs(), NULL, 0, &g_replayed) == APP_OK;
}

static void first_file(void) {
    fx_clear();
    fx_brand(1, "Invented Collective", "https://events.example/e/");
    fx_event(1, fx_now() + 86400, fx_now() + 90000, 1, "Invented Night");
    fx_event(2, fx_now() - 90000, fx_now() - 86400, 1, "Past Night");
    fx_event(3, fx_now() + 3600, fx_now() + 7200, 1, "Early Night");
}

static void second_file(void) {
    fx_clear();
    fx_event(4, fx_now() + 172800, fx_now() + 180000, 1, "Later Night");
}

static app_rc_t import_named(app_t *a, const char *name) {
    return app_import_file(a, name_of(name), &g_counts);
}

static void same(ctest_t *t, core_str_t got, core_str_t want) {
    CHECK(t, want.len > 0);
    CHECK_EQ_MEM(t, got.ptr, got.len, want.ptr, want.len);
}

static const cal_slice_t *calendar(const app_t *a) {
    return app_slice(a, CLUB_SLICE_CALENDAR, NULL);
}

static void same_calendar(ctest_t *t, const app_t *x, const app_t *y) {
    size_t nx = 0, ny = 0;
    const void *px = app_slice(x, CLUB_SLICE_CALENDAR, &nx);
    const void *py = app_slice(y, CLUB_SLICE_CALENDAR, &ny);
    CHECK(t, px != NULL && py != NULL);
    CHECK_EQ_MEM(t, px, nx, py, ny);
}

static unsigned listed_status(app_t *a) {
    return fx_status(fx_list(a));
}

static bool counted(uint64_t commands, uint64_t facts, uint64_t rejected) {
    return g_counts.commands == commands && g_counts.facts == facts && g_counts.rejected == rejected;
}

static bool started_with_first_file(void) {
    if (!fx_start()) {
        return false;
    }
    first_file();
    return fx_write_records("first.bin") && open_app(&g_app) &&
           import_named(&g_app, "first.bin") == APP_OK && counted(10, 10, 0);
}

static void t_open_on_an_empty_directory_creates_an_empty_log(ctest_t *t) {
    CHECK(t, fx_start());
    CHECK(t, open_app(&g_app));
    CHECK_EQ_U64(t, g_replayed.events, 0);
    CHECK_EQ_U64(t, g_replayed.torn_bytes, 0);
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES);
    CHECK(t, core_str_eq(app_log_name(), name_of("club.dlog")));
}

static void t_an_imported_file_is_listed_by_list_upcoming_events(ctest_t *t) {
    core_str_t r;
    CHECK(t, started_with_first_file());
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES + 10u * DLOG_REC_BYTES);
    r = fx_list(&g_app);
    CHECK_EQ_I64(t, fx_count(r), 2);
    CHECK(t, fx_lists(r, 0, "Early Night"));
    CHECK(t, fx_lists(r, 1, "Invented Night"));
}

static void t_importing_the_same_file_twice_appends_nothing_the_second_time(ctest_t *t) {
    CHECK(t, started_with_first_file());
    CHECK_EQ_I64(t, import_named(&g_app, "first.bin"), APP_OK);
    CHECK(t, counted(10, 0, 0));
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES + 10u * DLOG_REC_BYTES);
}

static void t_a_rejected_command_is_counted_and_logged(ctest_t *t) {
    CHECK(t, started_with_first_file());
    fx_clear();
    fx_bad_event(9);
    fx_drop(1);
    CHECK(t, fx_write_records("bad.bin"));
    CHECK_EQ_I64(t, import_named(&g_app, "bad.bin"), APP_OK);
    CHECK(t, counted(2, 2, 1));
    CHECK_EQ_I64(t, fx_count(fx_list(&g_app)), 1);
    CHECK_EQ_U64(t, calendar(&g_app)->n_rejected, 1);
}

static void t_reopening_replays_the_log_to_byte_identical_tool_output(ctest_t *t) {
    core_str_t before, after;
    CHECK(t, started_with_first_file());
    before = fx_keep(fx_list(&g_app), 0);
    CHECK(t, open_app(&g_again));
    CHECK_EQ_U64(t, g_replayed.events, 12);
    after = fx_keep(fx_list(&g_again), 1);
    CHECK(t, before.len > 0);
    CHECK_EQ_MEM(t, after.ptr, after.len, before.ptr, before.len);
    same_calendar(t, &g_again, &g_app);
}

static void t_a_torn_log_tail_is_cut_on_reopen_and_the_survivors_still_answer(ctest_t *t) {
    core_str_t before;
    CHECK(t, started_with_first_file());
    before = fx_keep(fx_list(&g_app), 0);
    second_file();
    CHECK(t, fx_write_records("second.bin"));
    CHECK(t, fx_arm(SIMFS_FAULT_TORN_APPEND, 50));
    CHECK(t, fx_arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(t, import_named(&g_app, "second.bin"), APP_E_LOG);
    CHECK(t, counted(0, 0, 0));
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES + 12u * DLOG_REC_BYTES + 50u);
    CHECK_EQ_U64(t, listed_status(&g_app), 500);
    CHECK(t, open_app(&g_again));
    CHECK_EQ_U64(t, g_replayed.events, 12);
    CHECK_EQ_U64(t, g_replayed.torn_bytes, 50);
    same(t, fx_list(&g_again), before);
}

static void t_a_failed_append_stops_the_import_and_every_later_operation(ctest_t *t) {
    core_str_t before;
    CHECK(t, started_with_first_file());
    before = fx_keep(fx_list(&g_app), 0);
    second_file();
    CHECK(t, fx_write_records("second.bin"));
    CHECK(t, fx_arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(t, import_named(&g_app, "second.bin"), APP_E_LOG);
    CHECK(t, counted(0, 0, 0));
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES + 12u * DLOG_REC_BYTES);
    CHECK_EQ_I64(t, import_named(&g_app, "second.bin"), APP_E_LOG);
    CHECK_EQ_I64(t, app_import(&g_app, NULL, 0, &g_counts), APP_E_LOG);
    CHECK_EQ_U64(t, listed_status(&g_app), 500);
    CHECK(t, open_app(&g_again));
    same(t, fx_list(&g_again), before);
    CHECK_EQ_I64(t, import_named(&g_again, "second.bin"), APP_OK);
    CHECK(t, counted(3, 3, 0));
    CHECK_EQ_I64(t, fx_count(fx_list(&g_again)), 3);
}

static void t_a_failed_append_midway_keeps_what_reached_the_log_for_the_reopen(ctest_t *t) {
    core_str_t r;
    CHECK(t, started_with_first_file());
    second_file();
    CHECK(t, fx_write_records("second.bin"));
    CHECK(t, fx_arm(SIMFS_FAULT_FSYNC_IO, 3));
    CHECK_EQ_I64(t, import_named(&g_app, "second.bin"), APP_E_LOG);
    CHECK(t, counted(2, 2, 0));
    CHECK(t, open_app(&g_again));
    CHECK_EQ_U64(t, g_replayed.events, 12);
    r = fx_list(&g_again);
    CHECK_EQ_I64(t, fx_count(r), 3);
    CHECK(t, fx_lists(r, 2, "Later Night"));
    CHECK(t, open_app(&g_app));
    same_calendar(t, &g_again, &g_app);
}

static void t_a_root_command_or_a_fact_is_not_imported(ctest_t *t) {
    club_tick_t tick = {fx_now(), 1000};
    ev_t e;
    CHECK(t, fx_start());
    CHECK(t, open_app(&g_app));
    CHECK(t, ev_put(&e, &club_root_types[0], &tick, sizeof tick));
    CHECK_EQ_U64(t, e.h.type, CLUB_TICK);
    first_file();
    fx_push(&e);
    CHECK(t, fx_write_records("tick.bin"));
    CHECK_EQ_I64(t, import_named(&g_app, "tick.bin"), APP_E_FORMAT);
    CHECK(t, counted(0, 0, 0));
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES);
}

static void t_any_module_command_is_imported_and_rejections_counted(ctest_t *t) {
    ev_t add;
    CHECK(t, fx_start());
    CHECK(t, open_app(&g_app));
    fx_clear();
    CHECK(t, people_make_add(&add, core_str_from_cstr("bea@example.com"), core_str_from_cstr("Bea Example")));
    fx_push(&add);
    fx_push(&add);
    fx_bad_event(9);
    CHECK(t, fx_write_records("mixed.bin"));
    CHECK_EQ_I64(t, import_named(&g_app, "mixed.bin"), APP_OK);
    CHECK(t, counted(3, 4, 2));
    CHECK_EQ_U64(t, people_count(app_slice(&g_app, CLUB_SLICE_PEOPLE, NULL)), 1);
}

static void t_a_buffer_import_counts_like_a_file_import(ctest_t *t) {
    size_t len = 0;
    const void *records;
    CHECK(t, fx_start());
    CHECK(t, open_app(&g_app));
    first_file();
    records = fx_records(&len);
    CHECK_EQ_I64(t, app_import(&g_app, records, len, &g_counts), APP_OK);
    CHECK(t, counted(10, 10, 0));
    CHECK_EQ_I64(t, app_import(&g_app, records, len - 1, &g_counts), APP_E_FORMAT);
    CHECK_EQ_I64(t, app_import(&g_app, NULL, 0, &g_counts), APP_OK);
    CHECK(t, counted(0, 0, 0));
}

static void t_a_file_that_is_not_whole_records_is_refused_whole(ctest_t *t) {
    size_t len = 0;
    const void *records;
    CHECK(t, fx_start());
    CHECK(t, open_app(&g_app));
    first_file();
    records = fx_records(&len);
    CHECK(t, fx_write_raw("odd.bin", records, len - 5));
    CHECK_EQ_I64(t, import_named(&g_app, "odd.bin"), APP_E_FORMAT);
    CHECK(t, counted(0, 0, 0));
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES);
}

static void t_a_non_command_record_is_refused_before_anything_is_imported(ctest_t *t) {
    CHECK(t, fx_start());
    CHECK(t, open_app(&g_app));
    first_file();
    fx_fact_record();
    CHECK(t, fx_write_records("mixed.bin"));
    CHECK_EQ_I64(t, import_named(&g_app, "mixed.bin"), APP_E_FORMAT);
    CHECK(t, counted(0, 0, 0));
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES);
    CHECK_EQ_I64(t, fx_count(fx_list(&g_app)), 0);
}

static void t_a_missing_or_invalid_import_name_is_refused(ctest_t *t) {
    CHECK(t, fx_start());
    CHECK(t, open_app(&g_app));
    CHECK_EQ_I64(t, import_named(&g_app, "absent.bin"), APP_E_NOT_FOUND);
    CHECK_EQ_I64(t, import_named(&g_app, "sub/file.bin"), APP_E_NAME);
    CHECK_EQ_I64(t, import_named(&g_app, ".hidden"), APP_E_NAME);
    CHECK_EQ_I64(t, app_import_file(&g_app, app_log_name(), &g_counts), APP_E_NAME);
    CHECK(t, fx_write_raw("empty.bin", NULL, 0));
    CHECK_EQ_I64(t, import_named(&g_app, "empty.bin"), APP_OK);
    CHECK(t, counted(0, 0, 0));
}

static void t_a_corrupt_log_refuses_to_open(ctest_t *t) {
    static const char junk[40] = "not a log at all, only invented bytes..";
    CHECK(t, fx_start());
    CHECK(t, fx_write_raw("club.dlog", junk, sizeof junk));
    CHECK(t, fx_access_log(&g_app));
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_E_CORRUPT);
    CHECK_EQ_I64(t, import_named(&g_app, "first.bin"), APP_E_ARG);
}

static void t_a_log_holding_a_command_refuses_to_replay(ctest_t *t) {
    dlog_t l;
    uint64_t n = 0, torn = 0;
    ev_t e;
    size_t len = 0;
    CHECK(t, fx_start());
    first_file();
    memcpy(&e, fx_records(&len), sizeof e);
    e.h.seq = 1;
    CHECK_EQ_I64(t, dlog_open(&l, fx_fs(), app_log_name(), 1, g_io, sizeof g_io, NULL, NULL, &n, &torn), DLOG_OK);
    CHECK_EQ_I64(t, dlog_append(&l, &e), DLOG_OK);
    CHECK(t, fx_access_log(&g_app));
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_E_REPLAY);
}

static void t_bad_open_arguments_are_refused(ctest_t *t) {
    static const core_str_t origins[9] = {{"https://a.example", 17}, {"https://b.example", 17}};
    static const core_str_t empty[1] = {{"", 0}};
    ports_kfs_t none = {NULL, NULL};
    CHECK(t, fx_start());
    CHECK_EQ_I64(t, app_open(NULL, fx_fs(), NULL, 0, &g_replayed), APP_E_ARG);
    CHECK_EQ_I64(t, app_open(&g_app, none, NULL, 0, &g_replayed), APP_E_ARG);
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, NULL), APP_E_ARG);
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), origins, 9, &g_replayed), APP_E_ARG);
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 1, &g_replayed), APP_E_ARG);
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), empty, 1, &g_replayed), APP_E_ARG);
    CHECK(t, fx_access_log(&g_app));
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), origins, 2, &g_replayed), APP_OK);
    CHECK_EQ_I64(t, app_import(NULL, NULL, 0, &g_counts), APP_E_ARG);
    CHECK_EQ_I64(t, app_import(&g_app, NULL, 96, &g_counts), APP_E_ARG);
    CHECK_EQ_I64(t, app_import_file(&g_app, name_of("x"), NULL), APP_E_ARG);
}

CTEST_SUITE("app_import",
            {"open_on_an_empty_directory_creates_an_empty_log", t_open_on_an_empty_directory_creates_an_empty_log},
            {"an_imported_file_is_listed_by_list_upcoming_events",
             t_an_imported_file_is_listed_by_list_upcoming_events},
            {"importing_the_same_file_twice_appends_nothing_the_second_time",
             t_importing_the_same_file_twice_appends_nothing_the_second_time},
            {"a_rejected_command_is_counted_and_logged", t_a_rejected_command_is_counted_and_logged},
            {"reopening_replays_the_log_to_byte_identical_tool_output",
             t_reopening_replays_the_log_to_byte_identical_tool_output},
            {"a_torn_log_tail_is_cut_on_reopen_and_the_survivors_still_answer",
             t_a_torn_log_tail_is_cut_on_reopen_and_the_survivors_still_answer},
            {"a_failed_append_stops_the_import_and_every_later_operation",
             t_a_failed_append_stops_the_import_and_every_later_operation},
            {"a_failed_append_midway_keeps_what_reached_the_log_for_the_reopen",
             t_a_failed_append_midway_keeps_what_reached_the_log_for_the_reopen},
            {"a_root_command_or_a_fact_is_not_imported", t_a_root_command_or_a_fact_is_not_imported},
            {"any_module_command_is_imported_and_rejections_counted",
             t_any_module_command_is_imported_and_rejections_counted},
            {"a_buffer_import_counts_like_a_file_import", t_a_buffer_import_counts_like_a_file_import},
            {"a_file_that_is_not_whole_records_is_refused_whole", t_a_file_that_is_not_whole_records_is_refused_whole},
            {"a_non_command_record_is_refused_before_anything_is_imported",
             t_a_non_command_record_is_refused_before_anything_is_imported},
            {"a_missing_or_invalid_import_name_is_refused", t_a_missing_or_invalid_import_name_is_refused},
            {"a_corrupt_log_refuses_to_open", t_a_corrupt_log_refuses_to_open},
            {"a_log_holding_a_command_refuses_to_replay", t_a_log_holding_a_command_refuses_to_replay},
            {"bad_open_arguments_are_refused", t_bad_open_arguments_are_refused})
