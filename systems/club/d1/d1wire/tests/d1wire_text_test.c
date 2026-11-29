#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/d1/d1wire/d1wire.h"

enum { HTTP_BAD_REQUEST = 400, HTTP_CONFLICT = 409, HTTP_SERVER = 500, HTTP_OK = 200, EMAIL_ROOM = 160 };

static const int64_t new_year_party_utc = 1798750800;
static const int64_t after_midnight_utc = 1798756200;
static const int64_t summer_after_midnight_utc = 1784151000;
static const int64_t spring_switch_night_utc = 1774819800;

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static bool slug_is(const char *name, int64_t start_utc, const char *want) {
    char out[CAL_TEXT];
    char padded[CAL_TEXT];
    size_t len = d1wire_slug(view(name), eutime_local_day(start_utc, CLUB_UTC_OFFSET_S), out);
    memset(padded, 0, sizeof padded);
    memcpy(padded, want, strlen(want));
    return len == strlen(want) && memcmp(out, padded, sizeof padded) == 0;
}

static void t_slug_drops_a_curly_apostrophe_and_appends_the_local_date(ctest_t *t) {
    CHECK(t, slug_is("New Year’s Party", new_year_party_utc, "new-years-party-12-31"));
}

static void t_slug_collapses_runs_of_space_and_dash_before_the_date(ctest_t *t) {
    CHECK(t, slug_is("  Jazz \t\n -- Night  ", new_year_party_utc, "jazz-night-12-31"));
    CHECK(t, slug_is("Rock & Roll", new_year_party_utc, "rock-roll-12-31"));
    CHECK(t, slug_is("Party-", new_year_party_utc, "party--12-31"));
    CHECK(t, slug_is("Зимна нощ 2", new_year_party_utc, "-2-12-31"));
}

static void t_slug_uses_the_local_date_across_midnight_and_summer_time(ctest_t *t) {
    CHECK(t, slug_is("Late", after_midnight_utc, "late-01-01"));
    CHECK(t, slug_is("Late", summer_after_midnight_utc, "late-07-16"));
    CHECK(t, slug_is("Late", spring_switch_night_utc, "late-03-30"));
}

static void t_slug_longer_than_fifty_six_bytes_is_empty(ctest_t *t) {
    char out[CAL_TEXT];
    char zero[CAL_TEXT];
    const char *fits = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    const char *longer = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    memset(zero, 0, sizeof zero);
    CHECK_EQ_U64(t, d1wire_slug(view(fits), 0, out), CAL_TEXT);
    CHECK_EQ_MEM(t, out + 50, 6, "-01-01", 6);
    memset(out, 'x', sizeof out);
    CHECK_EQ_U64(t, d1wire_slug(view(longer), 0, out), 0);
    CHECK_EQ_MEM(t, out, sizeof out, zero, sizeof zero);
    CHECK_EQ_U64(t, d1wire_slug(view("x"), 0, NULL), 0);
}

static bool email_is(const char *email, const char *want) {
    char out[EMAIL_ROOM];
    size_t len = d1wire_normalized_email(view(email), out, sizeof out);
    return len == strlen(want) && memcmp(out, want, len) == 0;
}

static void t_normalized_email_follows_the_website_rule(ctest_t *t) {
    CHECK(t, email_is(" A.Na+club@GMail.com", "ana@gmail.com"));
    CHECK(t, email_is("A.B+x@googlemail.com ", "ab@googlemail.com"));
    CHECK(t, email_is("Mila.Ivanova+tag@Example.com", "mila.ivanova@example.com"));
    CHECK(t, email_is("two@at@example.com", "two@at@example.com"));
    CHECK(t, email_is("@example.com", "@example.com"));
    CHECK(t, email_is("Plain+Tag", "plain+tag"));
    CHECK(t, email_is("guest@", "guest@"));
}

static void t_normalized_email_that_does_not_fit_writes_nothing(ctest_t *t) {
    char out[8];
    CHECK_EQ_U64(t, d1wire_normalized_email(view("long.address@example.com"), out, sizeof out), 0);
    CHECK_EQ_U64(t, d1wire_normalized_email(view("a@b.example"), NULL, 8), 0);
    CHECK_EQ_U64(t, d1wire_normalized_email((core_str_t){NULL, 0}, out, sizeof out), 0);
}

static void t_notes_hash_is_fnv_1a_64(ctest_t *t) {
    CHECK_EQ_U64(t, d1wire_notes_hash(view("")), 0xcbf29ce484222325u);
    CHECK_EQ_U64(t, d1wire_notes_hash(view("a")), 0xaf63dc4c8601ec8cu);
    CHECK_EQ_U64(t, d1wire_notes_hash(view("foobar")), 0x85944171f73967e8u);
}

static void t_manage_token_matches_the_contract_vector(ctest_t *t) {
    uint8_t ident[16];
    char out[D1_TOKEN_TEXT_BYTES];
    CHECK(t, club_id_from_uuid_text(ident, "2b7e1516-28ae-4d2a-9f15-88094f3c4a01", 36));
    CHECK(t, d1wire_manage_token(view("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"), ident, out));
    CHECK_EQ_MEM(t, out, sizeof out, "DtMWltMUzRDvkL4Eyy2s7RA7", D1_TOKEN_TEXT_BYTES);
}

static void t_manage_token_refuses_a_bad_key_and_null(ctest_t *t) {
    uint8_t ident[16] = {1};
    char out[D1_TOKEN_TEXT_BYTES];
    CHECK(t, !d1wire_manage_token(view("0011"), ident, out));
    CHECK(t, !d1wire_manage_token(view("zz112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"), ident, out));
    CHECK(t, !d1wire_manage_token(view("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"), NULL, out));
    CHECK(t, !d1wire_manage_token(view("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"), ident, NULL));
}

static bool verdict_is(const char *message, int64_t code, uint16_t status, uint8_t kind, uint8_t want,
                       const char *reason_want) {
    char reason[RESV_REASON_BYTES];
    char padded[RESV_REASON_BYTES];
    memset(reason, 'x', sizeof reason);
    memset(padded, 0, sizeof padded);
    memcpy(padded, reason_want, strlen(reason_want));
    return d1wire_error_verdict(view(message), code, status, kind, reason) == want &&
           memcmp(reason, padded, sizeof padded) == 0;
}

static void t_error_verdict_names_each_constraint(ctest_t *t) {
    CHECK(t, verdict_is("D1_ERROR: UNIQUE constraint failed: reservations.event_id, reservations.table_id: "
                        "SQLITE_CONSTRAINT",
                        7500, HTTP_BAD_REQUEST, RESV_BOOK, D1_DONE_FAILED, "website: table taken"));
    CHECK(t, verdict_is("UNIQUE constraint failed: reservations.event_id, reservations.normalized_email", 1,
                        HTTP_SERVER, RESV_BOOK, D1_DONE_FAILED, "website: guest already booked"));
    CHECK(t, verdict_is("UNIQUE constraint failed: reservations.manage_token", 1, HTTP_BAD_REQUEST, RESV_BOOK,
                        D1_DONE_FAILED, "website: manage token clash"));
    CHECK(t, verdict_is("UNIQUE constraint failed: reservations.id", 1, HTTP_BAD_REQUEST, RESV_BOOK, D1_DONE_UNSURE,
                        ""));
    CHECK(t, verdict_is("FOREIGN KEY constraint failed", 1, HTTP_BAD_REQUEST, RESV_UPDATE, D1_DONE_FAILED,
                        "website: no such event"));
    CHECK(t, verdict_is("CHECK constraint failed: party_size > 0", 1, HTTP_SERVER, RESV_UPDATE, D1_DONE_FAILED,
                        "website: value refused"));
    CHECK(t, verdict_is("NOT NULL constraint failed: reservations.name", 1, HTTP_BAD_REQUEST, RESV_BOOK,
                        D1_DONE_FAILED, "website: value missing"));
}

static void t_error_verdict_primary_key_clash_counts_only_for_a_booking(ctest_t *t) {
    CHECK(t, verdict_is("UNIQUE constraint failed: reservations.id", 7500, HTTP_BAD_REQUEST, RESV_UPDATE,
                        D1_DONE_FAILED, "website: refused (code 7500)"));
    CHECK(t, verdict_is("UNIQUE constraint failed: reservations.id", 7500, HTTP_SERVER, RESV_CANCEL, D1_DONE_NONE, ""));
}

static void t_error_verdict_other_client_errors_carry_only_the_code(ctest_t *t) {
    CHECK(t, verdict_is("no such column: Мила", 7500, HTTP_CONFLICT, RESV_UPDATE, D1_DONE_FAILED,
                        "website: refused (code 7500)"));
    CHECK(t, verdict_is("x", 999999999, HTTP_BAD_REQUEST, RESV_UPDATE, D1_DONE_FAILED,
                        "website: refused (code 999999999)"));
    CHECK(t, verdict_is("x", 0, HTTP_BAD_REQUEST, RESV_UPDATE, D1_DONE_FAILED, "website: refused (code 0)"));
    CHECK(t, verdict_is("x", 1000000000, HTTP_BAD_REQUEST, RESV_UPDATE, D1_DONE_FAILED, "website: refused"));
    CHECK(t, verdict_is("x", -1, HTTP_BAD_REQUEST, RESV_UPDATE, D1_DONE_FAILED, "website: refused"));
}

static void t_error_verdict_other_server_errors_judge_nothing(ctest_t *t) {
    CHECK(t, verdict_is("internal error", 7500, HTTP_SERVER, RESV_BOOK, D1_DONE_NONE, ""));
    CHECK(t, verdict_is("internal error", 7500, HTTP_OK, RESV_BOOK, D1_DONE_NONE, ""));
    CHECK_EQ_U64(t, d1wire_error_verdict(view("x"), 1, HTTP_BAD_REQUEST, RESV_BOOK, NULL), D1_DONE_NONE);
}

CTEST_SUITE("d1wire_text",
            {"slug_drops_a_curly_apostrophe_and_appends_the_local_date",
             t_slug_drops_a_curly_apostrophe_and_appends_the_local_date},
            {"slug_collapses_runs_of_space_and_dash_before_the_date",
             t_slug_collapses_runs_of_space_and_dash_before_the_date},
            {"slug_uses_the_local_date_across_midnight_and_summer_time",
             t_slug_uses_the_local_date_across_midnight_and_summer_time},
            {"slug_longer_than_fifty_six_bytes_is_empty", t_slug_longer_than_fifty_six_bytes_is_empty},
            {"normalized_email_follows_the_website_rule", t_normalized_email_follows_the_website_rule},
            {"normalized_email_that_does_not_fit_writes_nothing", t_normalized_email_that_does_not_fit_writes_nothing},
            {"notes_hash_is_fnv_1a_64", t_notes_hash_is_fnv_1a_64},
            {"manage_token_matches_the_contract_vector", t_manage_token_matches_the_contract_vector},
            {"manage_token_refuses_a_bad_key_and_null", t_manage_token_refuses_a_bad_key_and_null},
            {"error_verdict_names_each_constraint", t_error_verdict_names_each_constraint},
            {"error_verdict_primary_key_clash_counts_only_for_a_booking",
             t_error_verdict_primary_key_clash_counts_only_for_a_booking},
            {"error_verdict_other_client_errors_carry_only_the_code",
             t_error_verdict_other_client_errors_carry_only_the_code},
            {"error_verdict_other_server_errors_judge_nothing", t_error_verdict_other_server_errors_judge_nothing})
