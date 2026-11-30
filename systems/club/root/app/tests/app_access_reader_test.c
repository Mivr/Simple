#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/accessfx.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

enum { EXTRA_BYTES = 256, CLIENT_ID_LONGEST = 128 };

static const char k_reader_email[] = "invoice-reader@service.invalid";
static const char k_reader_name[] = "Invoice reader";
static const char k_reader_key[] = "ACCESS_READER_CLIENT_ID=";
static const char k_other_service[] = "Refused: this service token is not allowed here.";
static const char k_reserved_email[] = "Refused: this sign-in email is reserved for a service.";
static const char k_bad_reader[] = "ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters";

static app_t g_app;
static app_replay_t g_replayed;
static ev_t g_log[FX_LOG_MAX];
static char g_extra[EXTRA_BYTES];

static const char *reader_line(const char *value) {
    size_t key_len = strlen(k_reader_key);
    size_t value_len = strlen(value);
    memset(g_extra, 0, sizeof g_extra);
    memcpy(g_extra, k_reader_key, key_len);
    memcpy(g_extra + key_len, value, value_len);
    g_extra[key_len + value_len] = '\n';
    return g_extra;
}

static const char *repeated(char letter, size_t count) {
    static char text[EXTRA_BYTES];
    memset(text, 0, sizeof text);
    memset(text, letter, count);
    return text;
}

static bool enforced_with(const char *extra) {
    return fxa_open_with(&g_app, "enforce", extra, &g_replayed) && fxa_turns(&g_app) && fxn_key_fetches() == 1;
}

static bool enforced_with_reader(void) {
    return enforced_with(reader_line(fxa_reader_client_id));
}

static const people_slice_t *people(void) {
    return app_slice(&g_app, CLUB_SLICE_PEOPLE, NULL);
}

static uint32_t person_of(const char *email) {
    return people_by_email(people(), core_str_from_cstr(email));
}

static bool refused_as(core_str_t reply, const char *text) {
    return fx_status(reply) == 200 && fx_tool_error(reply) && fx_text_is(reply, text);
}

static bool stored(core_str_t reply) {
    return fx_status(reply) == 200 && !fx_tool_error(reply) && fx_text_starts(reply, "Stored; ticks");
}

static size_t calls_by(uint32_t person) {
    size_t records = fx_read_log(g_log, FX_LOG_MAX);
    size_t found = 0;
    club_called_t called;
    for (size_t slot = 0; slot < records; slot++) {
        if (g_log[slot].h.type == CLUB_CALLED) {
            memcpy(&called, g_log[slot].p.b, sizeof called);
            found += called.person == person ? 1u : 0u;
        }
    }
    return found;
}

static size_t all_calls(void) {
    size_t records = fx_read_log(g_log, FX_LOG_MAX);
    size_t found = 0;
    for (size_t slot = 0; slot < records; slot++) {
        found += g_log[slot].h.type == CLUB_CALLED ? 1u : 0u;
    }
    return found;
}

static app_rc_t open_reader(const char *value) {
    if (!fx_start()) {
        return APP_E_IO;
    }
    fx_set_now(FXA_NOW);
    fxa_prepare(&g_app);
    if (!fx_credentials_with_access(&g_app, "enforce", reader_line(value))) {
        return APP_E_CREDENTIALS;
    }
    return app_open(&g_app, fx_fs(), NULL, 0, &g_replayed);
}

static bool refused_as_bad_reader(app_rc_t rc) {
    return rc == APP_E_ACCESS && app_access_problem(&g_app) == APP_ACCESS_BAD_READER &&
           strcmp(app_access_problem_text(APP_ACCESS_BAD_READER), k_bad_reader) == 0;
}

static void t_the_reader_token_writes_as_invoice_reader_in_club_called(ctest_t *t) {
    uint32_t reader;
    CHECK(t, enforced_with_reader());
    CHECK(t, stored(fxa_call(&g_app, fxa_token_reader, "put_two")));
    reader = person_of(k_reader_email);
    CHECK(t, reader != 0);
    CHECK(t, core_str_eq(people_name(people(), reader), core_str_from_cstr(k_reader_name)));
    CHECK_EQ_U64(t, calls_by(reader), 1);
    CHECK_EQ_U64(t, all_calls(), 1);
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_reader, "show_records")));
    CHECK_EQ_U64(t, person_of(k_reader_email), reader);
    CHECK_EQ_U64(t, people_count(people()), 1);
}

static void t_another_client_id_is_refused_and_writes_nothing(ctest_t *t) {
    CHECK(t, enforced_with_reader());
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_other_service, "put_two"), k_other_service));
    CHECK_EQ_U64(t, fx_status(fxa_method(&g_app, fxa_token_other_service, "tools/list", "{}")), 200);
    CHECK_EQ_U64(t, person_of(k_reader_email), 0);
    CHECK_EQ_U64(t, all_calls(), 0);
}

static void t_without_the_key_no_service_token_is_a_caller(ctest_t *t) {
    CHECK(t, enforced_with(""));
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_reader, "put_two"), k_other_service));
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_other_service, "put_two"), k_other_service));
    CHECK_EQ_U64(t, person_of(k_reader_email), 0);
    CHECK_EQ_U64(t, all_calls(), 0);
}

static void t_email_tokens_are_unchanged_beside_the_reader(ctest_t *t) {
    uint32_t ana;
    CHECK(t, enforced_with_reader());
    CHECK(t, stored(fxa_call(&g_app, fxa_token_ok, "put_two")));
    ana = person_of(fxa_email);
    CHECK(t, ana != 0);
    CHECK(t, !core_str_eq(people_name(people(), ana), core_str_from_cstr(k_reader_name)));
    CHECK_EQ_U64(t, calls_by(ana), 1);
    CHECK(t, !fx_tool_error(fxa_call(&g_app, fxa_token_both, "show_records")));
    CHECK_EQ_U64(t, person_of(fxa_email), ana);
    CHECK_EQ_U64(t, people_count(people()), 1);
    CHECK_EQ_U64(t, person_of(k_reader_email), 0);
}

static void t_an_email_token_with_the_reader_email_is_refused(ctest_t *t) {
    CHECK(t, fxa_open_with(&g_app, "enforce", reader_line(fxa_reader_client_id), &g_replayed));
    fxn_keys_answer(APP_HTTPS_OK, 200, fxa_doc_reserved);
    CHECK(t, fxa_turns(&g_app));
    CHECK(t, refused_as(fxa_call(&g_app, fxa_token_reserved_email, "put_two"), k_reserved_email));
    CHECK_EQ_U64(t, person_of(k_reader_email), 0);
    CHECK_EQ_U64(t, all_calls(), 0);
    CHECK(t, stored(fxa_call(&g_app, fxa_token_ok, "put_two")));
}

static void t_the_log_line_says_which_identity_without_its_value(ctest_t *t) {
    CHECK(t, enforced_with_reader());
    fxa_forget_lines();
    (void)fxa_call(&g_app, fxa_token_ok, "show_records");
    (void)fxa_call(&g_app, fxa_token_reader, "show_records");
    (void)fxa_call(&g_app, fxa_token_no_email, "show_records");
    CHECK_EQ_U64(t, fxa_lines(), 3);
    CHECK(t, strstr(fxa_line(0), "verdict=ok") != NULL && strstr(fxa_line(0), " email=yes suppressed=") != NULL);
    CHECK(t, strstr(fxa_line(1), "verdict=ok") != NULL);
    CHECK(t, strstr(fxa_line(1), " email=no service=yes suppressed=") != NULL);
    CHECK(t, strstr(fxa_line(2), "verdict=email") != NULL && strstr(fxa_line(2), " email=no suppressed=") != NULL);
    CHECK(t, !fxa_logged("4c3b2a19"));
    CHECK(t, !fxa_logged("invoice-reader"));
    CHECK(t, !fxa_logged("Invoice reader"));
    CHECK(t, !fxa_logged("service.invalid"));
}

static void t_a_client_id_key_of_1_to_128_printable_bytes_opens(ctest_t *t) {
    CHECK_EQ_I64(t, open_reader("x"), APP_OK);
    CHECK_EQ_I64(t, open_reader(repeated('c', CLIENT_ID_LONGEST)), APP_OK);
    CHECK_EQ_I64(t, open_reader("~!#$%&'()*+,-./:;<=>?@[]^_`{|}"), APP_OK);
}

static void t_a_client_id_key_too_long_or_not_printable_refuses_to_open(ctest_t *t) {
    CHECK(t, refused_as_bad_reader(open_reader(repeated('c', CLIENT_ID_LONGEST + 1))));
    CHECK(t, refused_as_bad_reader(open_reader("4c3b 2a19.access")));
    CHECK(t, refused_as_bad_reader(open_reader("4c3b\t2a19.access")));
    CHECK(t, refused_as_bad_reader(open_reader("4c3b\x7f" "2a19.access")));
    CHECK(t, refused_as_bad_reader(open_reader("4c3b\xc3\xa9" "2a19.access")));
}

CTEST_SUITE("app_access_reader",
            {"the_reader_token_writes_as_invoice_reader_in_club_called",
             t_the_reader_token_writes_as_invoice_reader_in_club_called},
            {"another_client_id_is_refused_and_writes_nothing", t_another_client_id_is_refused_and_writes_nothing},
            {"without_the_key_no_service_token_is_a_caller", t_without_the_key_no_service_token_is_a_caller},
            {"email_tokens_are_unchanged_beside_the_reader", t_email_tokens_are_unchanged_beside_the_reader},
            {"an_email_token_with_the_reader_email_is_refused", t_an_email_token_with_the_reader_email_is_refused},
            {"the_log_line_says_which_identity_without_its_value",
             t_the_log_line_says_which_identity_without_its_value},
            {"a_client_id_key_of_1_to_128_printable_bytes_opens", t_a_client_id_key_of_1_to_128_printable_bytes_opens},
            {"a_client_id_key_too_long_or_not_printable_refuses_to_open",
             t_a_client_id_key_too_long_or_not_printable_refuses_to_open})
