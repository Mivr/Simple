#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/people/people/people.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"

static const char k_no_caller[] =
    "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.";
static const char k_bad_email[] = "Refused: the sign-in email cannot be used here.";
static const char k_list_full[] = "Refused: the caller could not be added to the people list, because it is full.";
static const char k_list_people[] = "{\"include_removed\":true}";

static app_t g_app;
static app_replay_t g_replayed;
static app_import_t g_counts;
static ev_t g_log[FX_LOG_MAX];

static bool opened(void) {
    return fx_start() && fx_access_log(&g_app) && app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK;
}

static const people_slice_t *people(void) {
    return app_slice(&g_app, CLUB_SLICE_PEOPLE, NULL);
}

static uint64_t log_bytes(void) {
    return fx_file_size(app_log_name());
}

static void refused_with(ctest_t *t, core_str_t r, const char *text) {
    CHECK_EQ_U64(t, fx_status(r), 200);
    CHECK(t, fx_tool_error(r));
    CHECK(t, fx_text_is(r, text));
}

static core_str_t call_with_header(const char *header) {
    app_serve_t kind;
    return fx_act(&g_app, header, "people", "list", k_list_people, &kind);
}

static void t_a_call_without_the_token_header_is_refused(ctest_t *t) {
    CHECK(t, opened());
    refused_with(t, call_with_header(""), k_no_caller);
    CHECK_EQ_U64(t, log_bytes(), DLOG_HDR_BYTES);
}

static void t_a_malformed_token_is_refused_as_no_caller(ctest_t *t) {
    CHECK(t, opened());
    refused_with(t, call_with_header("Cf-Access-Jwt-Assertion: not-a-token\r\n"), k_no_caller);
    refused_with(t, call_with_header("Cf-Access-Jwt-Assertion: a.b@c.d\r\n"), k_no_caller);
    refused_with(t, call_with_header("Cf-Access-Jwt-Assertion: \r\n"), k_no_caller);
    CHECK_EQ_U64(t, log_bytes(), DLOG_HDR_BYTES);
}

static const char *token_header(const char *payload) {
    static char line[8192];
    core_buf_t b;
    if (!core_buf_init(&b, line, sizeof line)) {
        return "";
    }
    core_buf_put_str(&b, core_str_from_cstr("Cf-Access-Jwt-Assertion: "));
    core_buf_put_str(&b, core_str_from_cstr(fx_jwt(payload)));
    core_buf_put_str(&b, core_str_from_cstr("\r\n"));
    return core_buf_cstr(&b);
}

static void t_a_token_without_a_string_email_is_refused_as_no_caller(ctest_t *t) {
    CHECK(t, opened());
    refused_with(t, call_with_header(token_header("{\"sub\":\"invented-subject\"}")), k_no_caller);
    refused_with(t, call_with_header(token_header("{\"email\":7}")), k_no_caller);
    refused_with(t, call_with_header(token_header("{\"user\":{\"email\":\"ana@example.com\"}}")), k_no_caller);
    refused_with(t, call_with_header(token_header("{\"email\":\"a@example.com\",\"email\":\"b@example.com\"}")),
                 k_no_caller);
    CHECK_EQ_U64(t, log_bytes(), DLOG_HDR_BYTES);
}

static void t_the_first_call_from_a_new_email_adds_the_person_exactly_once(ctest_t *t) {
    core_str_t r;
    size_t n;
    CHECK(t, opened());
    r = fx_act_as(&g_app, "Ana.Example@example.com", "people", "list", "{}");
    CHECK_EQ_U64(t, fx_status(r), 200);
    CHECK(t, !fx_tool_error(r));
    CHECK(t, fx_text_is(r, "Active people: 1.\nperson 1: Ana.Example; email Ana.Example@example.com; active\n"));
    r = fx_act_as(&g_app, "ana.example@EXAMPLE.com", "people", "list", "{}");
    CHECK(t, fx_text_starts(r, "Active people: 1.\n"));
    n = fx_read_log(g_log, FX_LOG_MAX);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, g_log[0].h.type, PEOPLE_ADDED);
    CHECK_EQ_U64(t, g_log[1].h.type, PEOPLE_EMAIL_SET);
    CHECK_EQ_U64(t, g_log[0].h.corr, 0);
    CHECK_EQ_U64(t, g_log[1].h.corr, 0);
    CHECK_EQ_U64(t, people_count(people()), 1);
}

static void t_two_callers_are_told_apart(ctest_t *t) {
    CHECK(t, opened());
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, "ana@example.com", "people", "list", "{}")));
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, "bea@example.com", "people", "list", "{}")));
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, "ana@example.com", "people", "list", "{}")));
    CHECK(t, !fx_tool_error(fx_act_as(&g_app, "bea@example.com", "people", "list", "{}")));
    CHECK_EQ_U64(t, people_count(people()), 2);
    CHECK_EQ_U64(t, people_by_email(people(), core_str_from_cstr("ana@example.com")), 1);
    CHECK_EQ_U64(t, people_by_email(people(), core_str_from_cstr("bea@example.com")), 2);
    CHECK_EQ_U64(t, fx_read_log(g_log, FX_LOG_MAX), 4);
}

static void t_an_unusable_email_is_refused_without_growing_the_log(ctest_t *t) {
    static const char *const emails[] = {
        "no-at-sign.example.com",
        "two@at@example.com",
        "@example.com",
        "space in@example.com",
        "a-very-long-local-part-that-goes-on-and-on-and-on@long.example.com",
    };
    CHECK(t, opened());
    for (size_t i = 0; i < sizeof emails / sizeof emails[0]; i++) {
        refused_with(t, fx_act_as(&g_app, emails[i], "people", "list", "{}"), k_bad_email);
        refused_with(t, fx_act_as(&g_app, emails[i], "people", "list", "{}"), k_bad_email);
    }
    CHECK_EQ_U64(t, log_bytes(), DLOG_HDR_BYTES);
    CHECK_EQ_U64(t, people_count(people()), 0);
}

static bool fill_people(void) {
    char email[32];
    size_t len = 0;
    fx_clear();
    for (unsigned i = 0; i < PEOPLE_CAP; i++) {
        core_buf_t b;
        ev_t add;
        if (!core_buf_init(&b, email, sizeof email)) {
            return false;
        }
        core_buf_put_str(&b, core_str_from_cstr("p"));
        core_buf_put_u64(&b, i);
        core_buf_put_str(&b, core_str_from_cstr("@example.com"));
        if (!people_make_add(&add, core_buf_str(&b), core_str_from_cstr("Invented Person"))) {
            return false;
        }
        fx_push(&add);
    }
    return app_import(&g_app, fx_records(&len), len, &g_counts) == APP_OK && g_counts.commands == PEOPLE_CAP;
}

static void t_a_full_people_list_refuses_a_new_caller_and_serves_known_ones(ctest_t *t) {
    uint64_t before;
    core_str_t r;
    CHECK(t, opened());
    CHECK(t, fill_people());
    CHECK_EQ_U64(t, people_count(people()), PEOPLE_CAP);
    before = log_bytes();
    refused_with(t, fx_act_as(&g_app, "late@example.com", "people", "list", "{}"), k_list_full);
    refused_with(t, fx_act_as(&g_app, "late@example.com", "people", "list", "{}"), k_list_full);
    CHECK_EQ_U64(t, log_bytes(), before);
    r = fx_act_as(&g_app, "p7@example.com", "people", "list", "{}");
    CHECK(t, !fx_tool_error(r));
    CHECK(t, fx_text_starts(r, "Active people: 128.\n"));
}

static void t_initialize_and_tools_list_need_no_caller(ctest_t *t) {
    app_serve_t kind;
    core_str_t r;
    const char *raw;
    CHECK(t, opened());
    raw = fx_post("", "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}");
    r = fx_serve(&g_app, raw, strlen(raw), false, &kind);
    CHECK_EQ_I64(t, kind, APP_ANSWER);
    CHECK_EQ_U64(t, fx_status(r), 200);
    CHECK(t, fx_str_is(fx_at(json_at(fx_at(fx_at(fx_json_body(r), "result"), "tools"), 0), "name"),
                       "calendar"));
    CHECK_EQ_U64(t, log_bytes(), DLOG_HDR_BYTES);
}

CTEST_SUITE("app_caller",
            {"a_call_without_the_token_header_is_refused", t_a_call_without_the_token_header_is_refused},
            {"a_malformed_token_is_refused_as_no_caller", t_a_malformed_token_is_refused_as_no_caller},
            {"a_token_without_a_string_email_is_refused_as_no_caller",
             t_a_token_without_a_string_email_is_refused_as_no_caller},
            {"the_first_call_from_a_new_email_adds_the_person_exactly_once",
             t_the_first_call_from_a_new_email_adds_the_person_exactly_once},
            {"two_callers_are_told_apart", t_two_callers_are_told_apart},
            {"an_unusable_email_is_refused_without_growing_the_log",
             t_an_unusable_email_is_refused_without_growing_the_log},
            {"a_full_people_list_refuses_a_new_caller_and_serves_known_ones",
             t_a_full_people_list_refuses_a_new_caller_and_serves_known_ones},
            {"initialize_and_tools_list_need_no_caller", t_initialize_and_tools_list_need_no_caller})
