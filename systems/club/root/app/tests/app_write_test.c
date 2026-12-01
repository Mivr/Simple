#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/people/people/people.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"

enum {
    TOOLSET_PEOPLE = 1,
    TOOL_ADD_PERSON = 1,
    ALL_SLICES = 64,
    SLICES_OF_FACTS = 27,
    SYNC_SLICES_ZERO_WITHOUT_A_TICK = 3
};

static const char k_ana[] = "ana@example.com";
static const char k_bea[] = "bea@example.com";
static const char k_add_cara[] = "{\"name\":\"Cara Example\",\"email\":\"cara@example.com\"}";

static app_t g_app, g_again;
static app_replay_t g_replayed;
static app_import_t g_counts;
static ev_t g_log[FX_LOG_MAX];

static bool opened(void) {
    return fx_start() && fx_access_log(&g_app) && app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK;
}

static bool opened_with_ana(void) {
    return opened() && !fx_tool_error(fx_act_as(&g_app, k_ana, "people", "list", "{}"));
}

static bool all_zero(const void *p, size_t n) {
    const unsigned char *bytes = p;
    for (size_t i = 0; p != NULL && i < n; i++) {
        if (bytes[i] != 0) {
            return false;
        }
    }
    return p != NULL;
}

static uint64_t log_bytes(void) {
    return fx_file_size(app_log_name());
}

static club_called_t called_at(size_t i) {
    club_called_t c;
    memset(&c, 0, sizeof c);
    memcpy(&c, g_log[i].p.b, sizeof c);
    return c;
}

static uint32_t person_of(const app_t *a, const char *email) {
    return people_by_email(app_slice(a, CLUB_SLICE_PEOPLE, NULL), core_str_from_cstr(email));
}

static bool has(core_str_t s, const char *needle) {
    size_t n = strlen(needle);
    for (size_t i = 0; n <= s.len && i <= s.len - n; i++) {
        if (memcmp(s.ptr + i, needle, n) == 0) {
            return true;
        }
    }
    return false;
}

static void t_a_write_appends_called_and_its_facts_in_one_batch_and_one_corr(ctest_t *t) {
    uint64_t syncs;
    core_str_t r;
    CHECK(t, opened_with_ana());
    syncs = fx_fsyncs();
    r = fx_act_as(&g_app, k_ana, "people", "add", k_add_cara);
    CHECK(t, !fx_tool_error(r));
    CHECK(t, fx_text_starts(r, "Added.\nperson 2: Cara Example; email cara@example.com; active\n"));
    CHECK_EQ_U64(t, fx_fsyncs(), syncs + 1u);
    CHECK_EQ_U64(t, fx_read_log(g_log, FX_LOG_MAX), 5);
    CHECK_EQ_U64(t, g_log[2].h.type, CLUB_CALLED);
    CHECK_EQ_U64(t, g_log[3].h.type, PEOPLE_ADDED);
    CHECK_EQ_U64(t, g_log[4].h.type, PEOPLE_EMAIL_SET);
    CHECK_EQ_U64(t, g_log[2].h.seq, 3);
    CHECK_EQ_U64(t, g_log[2].h.corr, 3);
    CHECK_EQ_U64(t, g_log[3].h.corr, 3);
    CHECK_EQ_U64(t, g_log[4].h.corr, 3);
    CHECK_EQ_U64(t, called_at(2).person, 1);
    CHECK_EQ_U64(t, called_at(2).toolset, TOOLSET_PEOPLE);
    CHECK_EQ_U64(t, called_at(2).tool, TOOL_ADD_PERSON);
    CHECK_EQ_I64(t, called_at(2).now_utc, fx_now());
}

static void t_a_new_caller_who_writes_is_added_first_with_corr_zero(ctest_t *t) {
    uint64_t syncs;
    CHECK(t, opened());
    syncs = fx_fsyncs();
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, k_bea, "people", "add", k_add_cara)));
    CHECK_EQ_U64(t, fx_fsyncs(), syncs + 2u);
    CHECK_EQ_U64(t, fx_read_log(g_log, FX_LOG_MAX), 5);
    CHECK_EQ_U64(t, g_log[0].h.type, PEOPLE_ADDED);
    CHECK_EQ_U64(t, g_log[0].h.corr, 0);
    CHECK_EQ_U64(t, g_log[1].h.corr, 0);
    CHECK_EQ_U64(t, g_log[2].h.type, CLUB_CALLED);
    CHECK_EQ_U64(t, g_log[2].h.corr, 3);
    CHECK_EQ_U64(t, called_at(2).person, person_of(&g_app, k_bea));
}

static void t_a_read_only_call_appends_nothing(ctest_t *t) {
    uint64_t bytes, syncs;
    CHECK(t, opened_with_ana());
    bytes = log_bytes();
    syncs = fx_fsyncs();
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, k_ana, "people", "list", "{\"include_removed\":true}")));
    CHECK_EQ_I64(t, fx_count(fx_list(&g_app)), 0);
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, k_ana, "calendar", "series", "{}")));
    CHECK(t, fx_text_starts(fx_act_as(&g_app, k_ana, "sync", "status", "{}"), "4 outside systems.\npos: "));
    CHECK_EQ_U64(t, log_bytes(), bytes);
    CHECK_EQ_U64(t, fx_fsyncs(), syncs);
}

static void t_a_write_call_that_changes_nothing_appends_nothing(ctest_t *t) {
    uint64_t bytes;
    core_str_t r;
    CHECK(t, opened_with_ana());
    bytes = log_bytes();
    r = fx_act_as(&g_app, k_ana, "people", "update", "{\"person\":1,\"name\":\"ana\"}");
    CHECK(t, !fx_tool_error(r));
    CHECK(t, fx_text_starts(r, "No change.\n"));
    r = fx_act_as(&g_app, k_ana, "sync", "run", "{}");
    CHECK(t, !fx_tool_error(r));
    CHECK(t, fx_text_starts(r, "Requested a sync of pos, access, website, viva; it runs in the background.\n"));
    CHECK_EQ_U64(t, log_bytes(), bytes);
}

static void t_a_refused_write_is_logged_under_its_call(ctest_t *t) {
    core_str_t r;
    size_t n;
    CHECK(t, opened_with_ana());
    r = fx_act_as(&g_app, k_ana, "people", "add", "{\"name\":\"Copy\",\"email\":\"ANA@example.com\"}");
    CHECK(t, fx_tool_error(r));
    CHECK(t, fx_text_starts(r, "Refused: the email ANA@example.com already belongs to person 1."));
    n = fx_read_log(g_log, FX_LOG_MAX);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_U64(t, g_log[2].h.type, CLUB_CALLED);
    CHECK_EQ_U64(t, g_log[3].h.type, PEOPLE_REJECTED);
    CHECK_EQ_U64(t, g_log[3].h.corr, g_log[2].h.corr);
}

static void t_two_callers_writing_alternately_are_named_in_their_called_facts(ctest_t *t) {
    size_t n;
    CHECK(t, opened_with_ana());
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, k_ana, "people", "add", "{\"name\":\"Dan Example\"}")));
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, k_bea, "people", "add", "{\"name\":\"Eve Example\"}")));
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, k_ana, "people", "update", "{\"person\":2,\"name\":\"Dan Other\"}")));
    n = fx_read_log(g_log, FX_LOG_MAX);
    CHECK_EQ_U64(t, n, 10);
    CHECK_EQ_U64(t, g_log[2].h.type, CLUB_CALLED);
    CHECK_EQ_U64(t, called_at(2).person, person_of(&g_app, k_ana));
    CHECK_EQ_U64(t, g_log[6].h.type, CLUB_CALLED);
    CHECK_EQ_U64(t, called_at(6).person, person_of(&g_app, k_bea));
    CHECK_EQ_U64(t, g_log[8].h.type, CLUB_CALLED);
    CHECK_EQ_U64(t, called_at(8).person, person_of(&g_app, k_ana));
    CHECK_EQ_U64(t, called_at(8).tool, 2);
    CHECK(t, person_of(&g_app, k_ana) != person_of(&g_app, k_bea));
}

static void stopped(ctest_t *t, core_str_t r, app_serve_t kind) {
    CHECK_EQ_I64(t, kind, APP_STOP);
    CHECK_EQ_U64(t, fx_status(r), 500);
    CHECK(t, has(r, "\r\nConnection: close\r\n"));
    CHECK(t, r.len >= 4 && memcmp(r.ptr + r.len - 4, "\r\n\r\n", 4) == 0);
}

static void t_a_failed_append_answers_500_and_stops_every_later_operation(ctest_t *t) {
    app_serve_t kind;
    uint64_t bytes;
    core_str_t r;
    CHECK(t, opened_with_ana());
    bytes = log_bytes();
    CHECK(t, fx_arm(SIMFS_FAULT_FSYNC_IO, 1));
    r = fx_act(&g_app, fx_caller(k_ana), "people", "add", k_add_cara, &kind);
    stopped(t, r, kind);
    CHECK_EQ_U64(t, log_bytes(), bytes);
    r = fx_act(&g_app, fx_caller(k_ana), "people", "list", "{}", &kind);
    stopped(t, r, kind);
    CHECK_EQ_I64(t, app_import(&g_app, NULL, 0, &g_counts), APP_E_LOG);
    CHECK(t, fx_access_log(&g_again));
    CHECK_EQ_I64(t, app_open(&g_again, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK_EQ_U64(t, g_replayed.events, 2);
    CHECK_EQ_U64(t, person_of(&g_again, "cara@example.com"), 0);
}

static void t_a_failed_append_while_adding_a_new_caller_stops_too(ctest_t *t) {
    app_serve_t kind;
    core_str_t r;
    CHECK(t, opened());
    CHECK(t, fx_arm(SIMFS_FAULT_FSYNC_IO, 1));
    r = fx_act(&g_app, fx_caller(k_bea), "people", "list", "{}", &kind);
    stopped(t, r, kind);
    CHECK_EQ_U64(t, log_bytes(), DLOG_HDR_BYTES);
}

static bool busy_history(void) {
    size_t len = 0;
    fx_clear();
    fx_brand(1, "Invented Collective", "https://events.example/e/");
    fx_event(1, fx_now() + 3600, fx_now() + 7200, 1, "Soon Night");
    fx_bad_event(2);
    return app_import(&g_app, fx_records(&len), len, &g_counts) == APP_OK &&
           !fx_tool_error(fx_act_as(&g_app, k_bea, "people", "add", k_add_cara)) &&
           !fx_tool_error(fx_act_as(&g_app, k_ana, "people", "update", "{\"person\":2,\"email\":\"\"}")) &&
           !fx_tool_error(fx_act_as(&g_app, k_ana, "people", "remove", "{\"person\":2}")) &&
           fx_tool_error(fx_act_as(&g_app, k_ana, "people", "update", "{\"person\":2,\"name\":\"Late\"}"));
}

static bool sync_slice_zero_in_both(uint8_t slice) {
    size_t before = 0, after = 0;
    const void *ran = app_slice(&g_app, slice, &before);
    const void *replayed = app_slice(&g_again, slice, &after);
    return before > 0 && all_zero(ran, before) && all_zero(replayed, after);
}

static void t_replaying_the_new_log_gives_every_slice_byte_for_byte(ctest_t *t) {
    size_t compared = 0;
    CHECK(t, opened_with_ana());
    CHECK(t, busy_history());
    CHECK(t, fx_access_log(&g_again));
    CHECK_EQ_I64(t, app_open(&g_again, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK_EQ_U64(t, g_replayed.events, fx_read_log(g_log, FX_LOG_MAX));
    for (unsigned s = 0; s < ALL_SLICES; s++) {
        size_t na = 0, nb = 0;
        const void *a = app_slice(&g_app, (uint8_t)s, &na);
        const void *b = app_slice(&g_again, (uint8_t)s, &nb);
        CHECK_EQ_U64(t, na, nb);
        if (a != NULL && b != NULL && s != CLUB_SLICE_ACCESS) {
            CHECK_EQ_MEM(t, a, na, b, nb);
            compared++;
        }
    }
    CHECK_EQ_U64(t, compared, SLICES_OF_FACTS + SYNC_SLICES_ZERO_WITHOUT_A_TICK);
    CHECK(t, sync_slice_zero_in_both(CLUB_SLICE_ICASH));
    CHECK(t, sync_slice_zero_in_both(CLUB_SLICE_D1));
    CHECK(t, sync_slice_zero_in_both(CLUB_SLICE_VIVA));
    CHECK(t, all_zero(app_slice(&g_again, CLUB_SLICE_ACCESS, NULL), sizeof(keysync_slice_t)));
}

enum { REGISTERED_FAMILIES = 15 };

static void t_tools_list_follows_the_registry_order(ctest_t *t) {
    static const char *const names[] = {"calendar", "people", "sync", "feedback", "money", "pos", "reservations",
                                        "shifts", "cash", "notifications", "bank", "invoices", "books", "monthend",
                                        "labour"};
    const json_value_t *tools;
    app_serve_t kind;
    core_str_t r;
    const char *raw;
    CHECK(t, opened());
    raw = fx_post("", "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}");
    r = fx_serve(&g_app, raw, strlen(raw), false, &kind);
    tools = fx_at(fx_at(fx_json_body(r), "result"), "tools");
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        CHECK(t, fx_str_is(fx_at(json_at(tools, i), "name"), names[i]));
    }
    CHECK(t, json_at(tools, REGISTERED_FAMILIES - 1) != NULL);
    CHECK(t, json_at(tools, REGISTERED_FAMILIES) == NULL);
}

CTEST_SUITE("app_write",
            {"a_write_appends_called_and_its_facts_in_one_batch_and_one_corr",
             t_a_write_appends_called_and_its_facts_in_one_batch_and_one_corr},
            {"a_new_caller_who_writes_is_added_first_with_corr_zero",
             t_a_new_caller_who_writes_is_added_first_with_corr_zero},
            {"a_read_only_call_appends_nothing", t_a_read_only_call_appends_nothing},
            {"a_write_call_that_changes_nothing_appends_nothing", t_a_write_call_that_changes_nothing_appends_nothing},
            {"a_refused_write_is_logged_under_its_call", t_a_refused_write_is_logged_under_its_call},
            {"two_callers_writing_alternately_are_named_in_their_called_facts",
             t_two_callers_writing_alternately_are_named_in_their_called_facts},
            {"a_failed_append_answers_500_and_stops_every_later_operation",
             t_a_failed_append_answers_500_and_stops_every_later_operation},
            {"a_failed_append_while_adding_a_new_caller_stops_too",
             t_a_failed_append_while_adding_a_new_caller_stops_too},
            {"replaying_the_new_log_gives_every_slice_byte_for_byte",
             t_replaying_the_new_log_gives_every_slice_byte_for_byte},
            {"tools_list_follows_the_registry_order", t_tools_list_follows_the_registry_order})
