#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

enum {
    EMAIL_ROOM = 64,
    ARRIVAL_EIGHT = 1200,
    PARTY_TWO = 2,
    SAMPLES = 4,
    DAY_SECONDS = 86400,
    HOUR_SECONDS = 3600,
    MINUTE_SECONDS = 60,
    THOUSAND = 1000,
    DECIMAL = 10,
    DAY_TEXT_LEN = 10
};

static const int64_t ms_2026_12_05_19h = 1796497200000;
static const int64_t ms_last_of_2199 = 7258118399999;
static const char contract_token[] = "DtMWltMUzRDvkL4Eyy2s7RA7";

static bool email_is(const char *email, const char *want) {
    char out[EMAIL_ROOM];
    size_t len = d1_request_normalized_email(fx_str(email), out, sizeof out);
    return len == strlen(want) && memcmp(out, want, len) == 0;
}

static void t_normalized_email_follows_the_website_rule(ctest_t *test) {
    CHECK(test, email_is(" A.Na+club@GMail.com", "ana@gmail.com"));
    CHECK(test, email_is("A.B+x@googlemail.com ", "ab@googlemail.com"));
    CHECK(test, email_is("Mila.Ivanova+tag@Example.com", "mila.ivanova@example.com"));
    CHECK(test, email_is("two@at@example.com", "two@at@example.com"));
    CHECK(test, email_is("@example.com", "@example.com"));
    CHECK(test, email_is("Plain+Tag", "plain+tag"));
    CHECK(test, email_is("guest@", "guest@"));
}

static void t_normalized_email_that_does_not_fit_writes_nothing(ctest_t *test) {
    char out[8];
    CHECK_EQ_U64(test, d1_request_normalized_email(fx_str("long.address@example.com"), out, sizeof out), 0);
    CHECK_EQ_U64(test, d1_request_normalized_email(fx_str("a@b.example"), NULL, 8), 0);
    CHECK_EQ_U64(test, d1_request_normalized_email((core_str_t){NULL, 0}, out, sizeof out), 0);
}

static void t_notes_hash_is_fnv_1a_64(ctest_t *test) {
    CHECK_EQ_U64(test, d1_request_notes_hash(fx_str("")), 0xcbf29ce484222325u);
    CHECK_EQ_U64(test, d1_request_notes_hash(fx_str("a")), 0xaf63dc4c8601ec8cu);
    CHECK_EQ_U64(test, d1_request_notes_hash(fx_str("foobar")), 0x85944171f73967e8u);
    CHECK_EQ_U64(test, d1_request_notes_hash((core_str_t){NULL, 0}), 0xcbf29ce484222325u);
}

static bool booking_sent(bench_sent *sent) {
    const char *texts[BENCH_TEXT_FIELDS] = {"Иван Пример", NULL, NULL, NULL, NULL};
    reservations_requested request = fx_request(RESERVATIONS_KIND_BOOK, fx_resv_a, RESERVATIONS_CHANGE_FIELDS_ALL);
    d1_request_fx_id(fx_event_a, request.event);
    memcpy(request.table, "A1", 2);
    request.party = PARTY_TWO;
    request.arrival_min = ARRIVAL_EIGHT;
    memcpy(request.lang, "bg", 2);
    return fx_change_built(D1_OP_PUSH, fx_prepared(&request, texts), 0, sent);
}

static void t_manage_token_matches_the_contract_vector(ctest_t *test) {
    bench_sent sent;
    CHECK(test, booking_sent(&sent));
    CHECK(test, fx_param_is(sent.body, 9, contract_token));
    CHECK_EQ_U64(test, strlen(contract_token), D1_REQUEST_TOKEN_TEXT_BYTES);
}

static cred_rc body_with_key(const bench_sent *sent, const char *key) {
    bench_secrets secrets = *bench_default_secrets();
    core_str_t out;
    secrets.value[3] = key;
    return d1_request_bench_fill(sent->parts.body, CRED_BODY_MAX, &secrets, &out);
}

static void t_manage_token_refuses_a_bad_key_and_null(ctest_t *test) {
    bench_sent sent;
    CHECK(test, booking_sent(&sent));
    CHECK(test, body_with_key(&sent, "zz112233445566778899aabbccddeeff00112233445566778899aabbccddeeff") != CRED_OK);
    CHECK(test, body_with_key(&sent, "001") != CRED_OK);
    CHECK(test, body_with_key(&sent, NULL) == CRED_NO_SECRET);
    CHECK(test, body_with_key(&sent, fx_manage_key) == CRED_OK);
}

static int64_t digits_of(const char *text, size_t count) {
    int64_t value = 0;
    for (size_t place = 0; place < count; place++) value = value * DECIMAL + (text[place] - '0');
    return value;
}

static int64_t key_ms(const char out[D1_REQUEST_KEY_TEXT_BYTES]) {
    int32_t day = 0;
    int64_t seconds;
    if (!eutime_day_from_text((core_str_t){out, DAY_TEXT_LEN}, &day)) return -1;
    if (out[10] != 'T' || out[13] != ':' || out[16] != ':' || out[19] != '.') return -1;
    seconds = (int64_t)day * DAY_SECONDS + digits_of(out + 11, 2) * HOUR_SECONDS + digits_of(out + 14, 2) * MINUTE_SECONDS +
              digits_of(out + 17, 2);
    return seconds * THOUSAND + digits_of(out + 20, 3);
}

static void t_key_text_writes_the_fixed_width_and_round_trips(ctest_t *test) {
    char out[D1_REQUEST_KEY_TEXT_BYTES];
    int64_t samples[SAMPLES] = {0, ms_2026_12_05_19h + 7, ms_2026_12_05_19h + 250, ms_last_of_2199};
    CHECK_EQ_U64(test, d1_request_key_text(ms_2026_12_05_19h + 7, out), D1_REQUEST_KEY_TEXT_BYTES);
    CHECK_EQ_MEM(test, out, sizeof out, "2026-12-05T19:00:00.007", D1_REQUEST_KEY_TEXT_BYTES);
    for (size_t place = 0; place < SAMPLES; place++) {
        CHECK_EQ_U64(test, d1_request_key_text(samples[place], out), D1_REQUEST_KEY_TEXT_BYTES);
        CHECK_EQ_I64(test, key_ms(out), samples[place]);
    }
}

static void t_key_text_refuses_times_outside_1970_to_2199(ctest_t *test) {
    char out[D1_REQUEST_KEY_TEXT_BYTES];
    memset(out, 'x', sizeof out);
    CHECK_EQ_U64(test, d1_request_key_text(-1, out), 0);
    CHECK_EQ_U64(test, d1_request_key_text(ms_last_of_2199 + 1, out), 0);
    CHECK_EQ_U64(test, d1_request_key_text(INT64_MIN, out), 0);
    CHECK_EQ_U64(test, d1_request_key_text(INT64_MAX, out), 0);
    CHECK_EQ_U64(test, d1_request_key_text(0, NULL), 0);
    CHECK_EQ_MEM(test, out, 1, "x", 1);
}

CTEST_SUITE("d1_request_text", {"normalized_email_follows_the_website_rule", t_normalized_email_follows_the_website_rule},
            {"normalized_email_that_does_not_fit_writes_nothing", t_normalized_email_that_does_not_fit_writes_nothing},
            {"notes_hash_is_fnv_1a_64", t_notes_hash_is_fnv_1a_64},
            {"manage_token_matches_the_contract_vector", t_manage_token_matches_the_contract_vector},
            {"manage_token_refuses_a_bad_key_and_null", t_manage_token_refuses_a_bad_key_and_null},
            {"key_text_writes_the_fixed_width_and_round_trips", t_key_text_writes_the_fixed_width_and_round_trips},
            {"key_text_refuses_times_outside_1970_to_2199", t_key_text_refuses_times_outside_1970_to_2199})
