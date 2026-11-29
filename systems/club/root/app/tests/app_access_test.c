#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/accessfx.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

static const char k_no_caller[] =
    "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.";
static const char k_cannot_check[] = "Refused: the server cannot check sign-ins right now. Try again in a minute.";
static const char k_expired[] = "Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.";
static const char k_no_email[] = "Refused: the sign-in carries no usable email address.";
static const char k_initialize[] =
    "{\"protocolVersion\":\"2025-06-18\",\"capabilities\":{},\"clientInfo\":{\"name\":\"x\",\"version\":\"1\"}}";

static app_t g_app, g_again;
static app_replay_t g_replayed;
static ev_t g_log[FX_LOG_MAX];

static bool enforced(void) {
    return fxa_open(&g_app, "enforce", &g_replayed) && fxa_turns(&g_app) && fxn_key_fetches() == 1;
}

static uint32_t person_of(const app_t *a, const char *email) {
    return people_by_email(app_slice(a, CLUB_SLICE_PEOPLE, NULL), core_str_from_cstr(email));
}

static bool refused_as(core_str_t reply, const char *text) {
    return fx_status(reply) == 200 && fx_tool_error(reply) && fx_text_is(reply, text);
}

static size_t called_count(size_t records, club_called_t *called) {
    size_t found = 0;
    memset(called, 0, sizeof *called);
    for (size_t slot = 0; slot < records; slot++) {
        if (g_log[slot].h.type == CLUB_CALLED) {
            memcpy(called, g_log[slot].p.b, sizeof *called);
            found++;
        }
    }
    return found;
}

static uint64_t log_bytes(void) {
    return fx_file_size(app_log_name());
}

static void t_a_signed_token_is_admitted_and_its_write_is_recorded(ctest_t *t) {
    core_str_t reply;
    size_t records;
    club_called_t called;
    CHECK(t, enforced());
    reply = fxa_call(&g_app, fxa_token_ok, "put_two");
    CHECK_EQ_U64(t, fx_status(reply), 200);
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, fx_text_starts(reply, "Stored; ticks"));
    CHECK(t, person_of(&g_app, fxa_email) != 0);
    CHECK_EQ_U64(t, person_of(&g_app, "ana@example.com"), 0);
    records = fx_read_log(g_log, FX_LOG_MAX);
    CHECK(t, called_count(records, &called) == 1);
    CHECK_EQ_U64(t, called.person, person_of(&g_app, fxa_email));
    CHECK_EQ_I64(t, called.now_utc, FXA_NOW);
    CHECK(t, app_wrote(&g_app));
    CHECK(t, !app_net_pending(&g_app));
}

static void t_a_bad_signature_is_403_without_a_body_for_every_method(ctest_t *t) {
    uint64_t bytes;
    CHECK(t, enforced());
    bytes = log_bytes();
    CHECK(t, fxa_bare(fxa_method(&g_app, fxa_token_forged, "initialize", k_initialize), 403));
    CHECK(t, fxa_bare(fxa_method(&g_app, fxa_token_forged, "tools/list", "{}"), 403));
    CHECK(t, fxa_bare(fxa_call(&g_app, fxa_token_forged, "put_two"), 403));
    CHECK(t, fxa_bare(fxa_call(&g_app, fxa_token_alg_none, "show_records"), 403));
    CHECK(t, fxa_bare(fxa_call(&g_app, "not.a.token", "show_records"), 403));
    CHECK_EQ_U64(t, log_bytes(), bytes);
    CHECK_EQ_U64(t, person_of(&g_app, fxa_email), 0);
    CHECK_EQ_U64(t, fxn_key_fetches(), 1);
    CHECK(t, !app_net_pending(&g_app));
}

static void t_a_token_without_email_is_refused_in_words(ctest_t *t) {
    CHECK(t, enforced());
    CHECK_EQ_U64(t, fx_status(fxa_method(&g_app, fxa_token_no_email, "tools/list", "{}")), 200);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_no_email, "show_records"), k_no_email));
}

static void t_without_a_header_there_is_no_caller(ctest_t *t) {
    CHECK(t, enforced());
    CHECK(t, refused_as(fxa_call(&g_app, NULL, "show_records"), k_no_caller));
    CHECK_EQ_U64(t, fxa_lines(), 1);
}

static void t_the_same_token_after_its_expiry_is_refused_as_expired(ctest_t *t) {
    CHECK(t, enforced());
    fx_set_now(FXA_EXP + 59);
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_ok, "show_records")));
    fx_set_now(FXA_EXP + 60);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_ok, "show_records"), k_expired));
    CHECK_EQ_U64(t, fx_status(fxa_method(&g_app, fxa_token_ok, "tools/list", "{}")), 200);
    fx_set_now(FXA_NBF - 61);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_ok, "show_records"), k_expired));
    CHECK(t, !app_net_pending(&g_app));
}

static void t_an_unknown_key_triggers_one_fetch_a_minute(ctest_t *t) {
    CHECK(t, enforced());
    fxn_keys_answer(APP_HTTPS_OK, 200, fxa_doc_two);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_unknown_kid, "show_records"), k_cannot_check));
    CHECK(t, !app_net_pending(&g_app));
    fx_advance(59000);
    fx_set_now(FXA_NOW + 59);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_unknown_kid, "show_records"), k_cannot_check));
    CHECK(t, !app_net_pending(&g_app));
    fx_advance(1000);
    fx_set_now(FXA_NOW + 60);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_unknown_kid, "show_records"), k_cannot_check));
    CHECK(t, app_net_pending(&g_app));
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_unknown_kid, "show_records"), k_cannot_check));
    CHECK(t, fxa_turns(&g_app));
    CHECK_EQ_U64(t, fxn_key_fetches(), 2);
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_unknown_kid, "show_records")));
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_ok, "show_records")));
    CHECK(t, fxa_logged("clubd: access keys ok http=200 keys=3 skipped=0 dropped=0 "
                        "kids=5c1f0e7a,9d22a6b1,invented-key-1"));
}

static void t_a_withdrawn_key_stops_verifying_after_the_next_fetch(ctest_t *t) {
    CHECK(t, fxa_open(&g_app, "enforce", &g_replayed));
    fxn_keys_answer(APP_HTTPS_OK, 200, fxa_doc_two);
    CHECK(t, fxa_turns(&g_app));
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_unknown_kid, "show_records")));
    fxn_keys_answer(APP_HTTPS_OK, 200, fxa_doc_one);
    fx_advance(3600000);
    CHECK_EQ_I64(t, app_tick(&g_app, FXA_NOW + 3600, fx_mono_now()), APP_OK);
    CHECK(t, fxa_turns(&g_app));
    CHECK_EQ_U64(t, fxn_key_fetches(), 2);
    fx_set_now(FXA_EXP);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_unknown_kid, "show_records"), k_cannot_check));
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_ok, "show_records")));
}

static void t_without_network_at_start_callers_are_not_checked_until_a_fetch(ctest_t *t) {
    CHECK(t, fxa_open(&g_app, NULL, &g_replayed));
    fxn_keys_answer(APP_HTTPS_UNREACHABLE, 0, NULL);
    CHECK(t, fxa_turns(&g_app));
    CHECK_EQ_U64(t, fx_status(fxa_method(&g_app, fxa_token_ok, "initialize", k_initialize)), 200);
    CHECK_EQ_U64(t, fx_status(fxa_method(&g_app, fxa_token_ok, "tools/list", "{}")), 200);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_ok, "put_two"), k_cannot_check));
    CHECK(t, !app_net_pending(&g_app));
    CHECK_EQ_U64(t, person_of(&g_app, fxa_email), 0);
    fx_advance(60000);
    fx_set_now(FXA_NOW + 60);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_ok, "show_records"), k_cannot_check));
    CHECK(t, fxa_turns(&g_app));
    CHECK_EQ_U64(t, fxn_key_fetches(), 2);
    fx_advance(120000);
    fx_set_now(FXA_NOW + 180);
    fxn_keys_answer(APP_HTTPS_OK, 200, fxa_doc_one);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_ok, "show_records"), k_cannot_check));
    CHECK(t, fxa_turns(&g_app));
    CHECK_EQ_U64(t, fxn_key_fetches(), 3);
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_ok, "put_two")));
    CHECK(t, person_of(&g_app, fxa_email) != 0);
}

static core_str_t g_inside;

static void serve_inside(void *ctx) {
    app_t *a = ctx;
    fxn_during_exchange(NULL, NULL);
    g_inside = fx_keep(fxa_call(a, fxa_token_ok, "show_records"), 0);
}

static void t_no_token_is_checked_while_an_exchange_is_open(ctest_t *t) {
    CHECK(t, enforced());
    fx_advance(3600000);
    fx_set_now(FXA_NOW + 3600);
    CHECK_EQ_I64(t, app_tick(&g_app, FXA_NOW + 3600, fx_mono_now()), APP_OK);
    fx_set_now(FXA_EXP);
    fxn_during_exchange(serve_inside, &g_app);
    fxa_forget_lines();
    CHECK(t, fxa_turns(&g_app));
    CHECK(t, refused_as(g_inside, k_cannot_check));
    CHECK_EQ_STR(t, fxa_line(0), "clubd: access enforce verdict=internal kid=- exp_in=- email=no suppressed=0");
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_ok, "show_records")));
}

static void t_replay_of_the_log_is_unaffected_by_the_check(ctest_t *t) {
    size_t records;
    CHECK(t, enforced());
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_ok, "put_two")));
    CHECK(t, fx_status(fxa_call(&g_app, fxa_token_forged, "put_two")) == 403);
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_unknown_kid, "put_two"), k_cannot_check));
    CHECK(t, fxa_turns(&g_app));
    records = fx_read_log(g_log, FX_LOG_MAX);
    for (size_t slot = 0; slot < records; slot++) {
        CHECK(t, g_log[slot].h.type < CLUB_BASE_ACCESS || g_log[slot].h.type > CLUB_BASE_ACCESS + 0xFF);
    }
    fxa_prepare(&g_again);
    fxn_keys_answer(APP_HTTPS_UNREACHABLE, 0, NULL);
    CHECK(t, fx_credentials_with_access(&g_again, "enforce", ""));
    CHECK_EQ_I64(t, app_open(&g_again, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK_EQ_U64(t, g_replayed.events, records);
    CHECK_EQ_U64(t, fxn_key_fetches(), 0);
    CHECK(t, memcmp(app_slice(&g_app, CLUB_SLICE_PEOPLE, NULL), app_slice(&g_again, CLUB_SLICE_PEOPLE, NULL),
                    sizeof(people_slice_t)) == 0);
    CHECK(t, memcmp(app_slice(&g_app, FXN_SLICE_RECORDS, NULL), app_slice(&g_again, FXN_SLICE_RECORDS, NULL),
                    sizeof(fxn_records_slice_t)) == 0);
    CHECK_EQ_U64(t, person_of(&g_again, fxa_email), person_of(&g_app, fxa_email));
}

CTEST_SUITE("app_access",
            {"a_signed_token_is_admitted_and_its_write_is_recorded",
             t_a_signed_token_is_admitted_and_its_write_is_recorded},
            {"a_bad_signature_is_403_without_a_body_for_every_method",
             t_a_bad_signature_is_403_without_a_body_for_every_method},
            {"a_token_without_email_is_refused_in_words", t_a_token_without_email_is_refused_in_words},
            {"without_a_header_there_is_no_caller", t_without_a_header_there_is_no_caller},
            {"the_same_token_after_its_expiry_is_refused_as_expired",
             t_the_same_token_after_its_expiry_is_refused_as_expired},
            {"an_unknown_key_triggers_one_fetch_a_minute", t_an_unknown_key_triggers_one_fetch_a_minute},
            {"a_withdrawn_key_stops_verifying_after_the_next_fetch",
             t_a_withdrawn_key_stops_verifying_after_the_next_fetch},
            {"without_network_at_start_callers_are_not_checked_until_a_fetch",
             t_without_network_at_start_callers_are_not_checked_until_a_fetch},
            {"no_token_is_checked_while_an_exchange_is_open", t_no_token_is_checked_while_an_exchange_is_open},
            {"replay_of_the_log_is_unaffected_by_the_check", t_replay_of_the_log_is_unaffected_by_the_check})
