#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

enum { HTTP_BAD_REQUEST = 400, HTTP_CONFLICT = 409, HTTP_SERVER = 500, HTTP_OK = 200 };

static const int64_t new_year_party_utc = 1798750800;
static const int64_t after_midnight_utc = 1798756200;
static const int64_t summer_after_midnight_utc = 1784151000;
static const int64_t spring_switch_night_utc = 1774819800;

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static size_t slug_of(const char *name, int64_t start_utc, char out[D1_PARSE_NAME_MAX]) {
    static d1_parse_row row;
    memset(&row, 0, sizeof row);
    row.slug_len = (uint8_t)d1_parse_slug_body(core_str_trim(view(name)), row.slug_body, &row.slug_fits);
    return d1_parse_slug_join(&row, eutime_local_day(start_utc, D1_PARSE_UTC_OFFSET_S), out);
}

static bool slug_is(const char *name, int64_t start_utc, const char *want) {
    char out[D1_PARSE_NAME_MAX];
    char padded[D1_PARSE_NAME_MAX];
    size_t len = slug_of(name, start_utc, out);
    memset(padded, 0, sizeof padded);
    memcpy(padded, want, strlen(want));
    return len == strlen(want) && memcmp(out, padded, sizeof padded) == 0;
}

static void t_slug_drops_a_curly_apostrophe_and_appends_the_local_date(ctest_t *test) {
    CHECK(test, slug_is("New Year’s Party", new_year_party_utc, "new-years-party-12-31"));
}

static void t_slug_collapses_runs_of_space_and_dash_before_the_date(ctest_t *test) {
    CHECK(test, slug_is("  Jazz \t\n -- Night  ", new_year_party_utc, "jazz-night-12-31"));
    CHECK(test, slug_is("Rock & Roll", new_year_party_utc, "rock-roll-12-31"));
    CHECK(test, slug_is("Party-", new_year_party_utc, "party--12-31"));
    CHECK(test, slug_is("Северна вечер 2", new_year_party_utc, "-2-12-31"));
}

static void t_slug_uses_the_local_date_across_midnight_and_summer_time(ctest_t *test) {
    CHECK(test, slug_is("Late", after_midnight_utc, "late-01-01"));
    CHECK(test, slug_is("Late", summer_after_midnight_utc, "late-07-16"));
    CHECK(test, slug_is("Late", spring_switch_night_utc, "late-03-30"));
}

static void t_slug_longer_than_fifty_six_bytes_is_empty(ctest_t *test) {
    char out[D1_PARSE_NAME_MAX];
    char zero[D1_PARSE_NAME_MAX];
    const char *fits = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    const char *longer = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    memset(zero, 0, sizeof zero);
    CHECK_EQ_U64(test, slug_of(fits, 0, out), D1_PARSE_NAME_MAX);
    CHECK_EQ_MEM(test, out + 50, 6, "-01-01", 6);
    memset(out, 'x', sizeof out);
    CHECK_EQ_U64(test, slug_of(longer, 0, out), 0);
    CHECK_EQ_MEM(test, out, sizeof out, zero, sizeof zero);
}

static void t_notes_hash_is_fnv_1a_64(ctest_t *test) {
    CHECK_EQ_U64(test, d1_parse_notes_hash(view("")), 0xcbf29ce484222325u);
    CHECK_EQ_U64(test, d1_parse_notes_hash((core_str_t){NULL, 0}), 0xcbf29ce484222325u);
    CHECK_EQ_U64(test, d1_parse_notes_hash(view("a")), 0xaf63dc4c8601ec8cu);
    CHECK_EQ_U64(test, d1_parse_notes_hash(view("foobar")), 0x85944171f73967e8u);
}

static void t_cut_never_splits_a_character(ctest_t *test) {
    CHECK_EQ_U64(test, d1_parse_cut(view("ЯЯЯ"), 5).len, 4);
    CHECK_EQ_U64(test, d1_parse_cut(view("ЯЯЯ"), 6).len, 6);
    CHECK_EQ_U64(test, d1_parse_cut(view("€€"), 5).len, 3);
    CHECK_EQ_U64(test, d1_parse_cut(view("ab"), 1).len, 1);
}

typedef struct verdict_case {
    const char *message;
    int64_t code;
    uint16_t status;
    uint8_t kind;
    uint8_t want;
    const char *reason;
} verdict_case;

static bool verdict_is(verdict_case item) {
    char reason[D1_PARSE_REASON_BYTES];
    char padded[D1_PARSE_REASON_BYTES];
    memset(reason, 'x', sizeof reason);
    memset(padded, 0, sizeof padded);
    memcpy(padded, item.reason, strlen(item.reason));
    return d1_parse_error_verdict(d1_parse_error_row(view(item.message), item.kind), item.code, item.status, reason) ==
               item.want &&
           memcmp(reason, padded, sizeof padded) == 0;
}

static void t_error_verdict_names_each_constraint(ctest_t *test) {
    CHECK(test, verdict_is((verdict_case){"D1_ERROR: UNIQUE constraint failed: reservations.event_id, reservations.table_id: "
                           "SQLITE_CONSTRAINT",
                           7500, HTTP_BAD_REQUEST, RESERVATIONS_KIND_BOOK, D1_DONE_FAILED, "website: table taken"}));
    CHECK(test, verdict_is((verdict_case){"UNIQUE constraint failed: reservations.event_id, reservations.normalized_email", 1,
                           HTTP_SERVER, RESERVATIONS_KIND_BOOK, D1_DONE_FAILED, "website: guest already booked"}));
    CHECK(test, verdict_is((verdict_case){"UNIQUE constraint failed: reservations.manage_token", 1, HTTP_BAD_REQUEST,
                           RESERVATIONS_KIND_BOOK, D1_DONE_FAILED, "website: manage token clash"}));
    CHECK(test, verdict_is((verdict_case){"UNIQUE constraint failed: reservations.id", 1, HTTP_BAD_REQUEST, RESERVATIONS_KIND_BOOK,
                           D1_DONE_UNSURE, ""}));
    CHECK(test, verdict_is((verdict_case){"FOREIGN KEY constraint failed", 1, HTTP_BAD_REQUEST, RESERVATIONS_KIND_UPDATE,
                           D1_DONE_FAILED, "website: no such event"}));
    CHECK(test, verdict_is((verdict_case){"CHECK constraint failed: party_size > 0", 1, HTTP_SERVER, RESERVATIONS_KIND_UPDATE,
                           D1_DONE_FAILED, "website: value refused"}));
    CHECK(test, verdict_is((verdict_case){"NOT NULL constraint failed: reservations.name", 1, HTTP_BAD_REQUEST,
                           RESERVATIONS_KIND_BOOK, D1_DONE_FAILED, "website: value missing"}));
}

static void t_error_verdict_primary_key_clash_counts_only_for_a_booking(ctest_t *test) {
    CHECK(test, verdict_is((verdict_case){"UNIQUE constraint failed: reservations.id", 7500, HTTP_BAD_REQUEST,
                           RESERVATIONS_KIND_UPDATE, D1_DONE_FAILED, "website: refused (code 7500)"}));
    CHECK(test, verdict_is((verdict_case){"UNIQUE constraint failed: reservations.id", 7500, HTTP_SERVER, RESERVATIONS_KIND_CANCEL,
                           D1_DONE_NONE, ""}));
}

static void t_error_verdict_other_client_errors_carry_only_the_code(ctest_t *test) {
    CHECK(test, verdict_is((verdict_case){"no such column: Тодор", 7500, HTTP_CONFLICT, RESERVATIONS_KIND_UPDATE, D1_DONE_FAILED,
                           "website: refused (code 7500)"}));
    CHECK(test, verdict_is((verdict_case){"x", 999999999, HTTP_BAD_REQUEST, RESERVATIONS_KIND_UPDATE, D1_DONE_FAILED,
                           "website: refused (code 999999999)"}));
    CHECK(test, verdict_is((verdict_case){"x", 0, HTTP_BAD_REQUEST, RESERVATIONS_KIND_UPDATE, D1_DONE_FAILED,
                           "website: refused (code 0)"}));
    CHECK(test, verdict_is((verdict_case){"x", 1000000000, HTTP_BAD_REQUEST, RESERVATIONS_KIND_UPDATE, D1_DONE_FAILED,
                           "website: refused"}));
    CHECK(test, verdict_is((verdict_case){"x", -1, HTTP_BAD_REQUEST, RESERVATIONS_KIND_UPDATE, D1_DONE_FAILED, "website: refused"}));
}

static void t_error_verdict_other_server_errors_judge_nothing(ctest_t *test) {
    CHECK(test, verdict_is((verdict_case){"internal error", 7500, HTTP_SERVER, RESERVATIONS_KIND_BOOK, D1_DONE_NONE, ""}));
    CHECK(test, verdict_is((verdict_case){"internal error", 7500, HTTP_OK, RESERVATIONS_KIND_BOOK, D1_DONE_NONE, ""}));
    CHECK_EQ_U64(test, d1_parse_error_row((core_str_t){NULL, 0}, RESERVATIONS_KIND_BOOK), D1_PARSE_ERROR_ROWS);
}

CTEST_SUITE("d1_parse_text",
            {"slug_drops_a_curly_apostrophe_and_appends_the_local_date",
             t_slug_drops_a_curly_apostrophe_and_appends_the_local_date},
            {"slug_collapses_runs_of_space_and_dash_before_the_date",
             t_slug_collapses_runs_of_space_and_dash_before_the_date},
            {"slug_uses_the_local_date_across_midnight_and_summer_time",
             t_slug_uses_the_local_date_across_midnight_and_summer_time},
            {"slug_longer_than_fifty_six_bytes_is_empty", t_slug_longer_than_fifty_six_bytes_is_empty},
            {"notes_hash_is_fnv_1a_64", t_notes_hash_is_fnv_1a_64},
            {"cut_never_splits_a_character", t_cut_never_splits_a_character},
            {"error_verdict_names_each_constraint", t_error_verdict_names_each_constraint},
            {"error_verdict_primary_key_clash_counts_only_for_a_booking",
             t_error_verdict_primary_key_clash_counts_only_for_a_booking},
            {"error_verdict_other_client_errors_carry_only_the_code",
             t_error_verdict_other_client_errors_carry_only_the_code},
            {"error_verdict_other_server_errors_judge_nothing", t_error_verdict_other_server_errors_judge_nothing})
