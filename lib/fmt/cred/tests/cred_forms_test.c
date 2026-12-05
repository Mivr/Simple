#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/hmac/hmac.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { TEMPLATE_ROOM = 2048, TAKEN_ROOM = CRED_VALUE_MAX + 1, BODY_ROOM = 5000, BEARER_BYTES = 7 };

static const char manage_uuid[] = "3f2a6c1e-8d4b-4e7a-9c5d-1a2b3c4d5e6f";
static const char vector_uuid[] = "2b7e1516-28ae-4d2a-9f15-88094f3c4a01";
static const char vector_key[] = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
static const char invented_key[] = "a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90";
static const char icash_login_body[] = "api_key=api-key%20fake%2F1&nonce=1764000123&signature="
                                       "4DB3025300299760C4A3DB7D565A29A1E6F0C82A7AE577659D1E68454F785457"
                                       "&WareHouseID=wh%2042&UserID=user%2B7";

static const char base64url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static char g_template_room[TEMPLATE_ROOM];
static core_buf_t g_template;
static cred_writer g_writer;
static credfx_filled g_filled;
static cred_captured g_captured;
static char g_taken_value[TAKEN_ROOM];
static char g_body[BODY_ROOM];

static core_str_t view(const char *text) {
    return credfx_view(text);
}

static void start_writer(void) {
    (void)core_buf_init(&g_template, g_template_room, sizeof g_template_room);
    memset(&g_writer, 0, sizeof g_writer);
    g_writer.out = &g_template;
}

static bool written_whole(void) {
    return !core_buf_overflow(&g_template) && g_writer.depth == 0 && cred_check(core_buf_str(&g_template)) == CRED_OK;
}

static bool rules_whole(void) {
    return !core_buf_overflow(&g_template) && g_writer.depth == 0 && g_writer.segments == 3;
}

static void close_times(int times) {
    for (int count = 0; count < times; count++) {
        cred_close(&g_writer);
    }
}

static void write_basic(const char *user, const char *password) {
    start_writer();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_literal(&g_writer, view("Basic "));
    cred_open(&g_writer, CRED_BASE64, 0);
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_name(&g_writer, CRED_SECRET, view(user));
    cred_put_literal(&g_writer, view(":"));
    cred_put_name(&g_writer, CRED_SECRET, view(password));
    close_times(3);
}

static cred_rc fill_viva_basic(const char *client, const char *secret, const char *host) {
    credfx_secret secrets[] = {{"VIVA_ACCOUNT_CLIENT_ID", client, "accounts.example", false},
                               {"VIVA_ACCOUNT_CLIENT_SECRET", secret, "accounts.example", false}};
    credfx_store store = {secrets, 2, host};
    write_basic("VIVA_ACCOUNT_CLIENT_ID", "VIVA_ACCOUNT_CLIENT_SECRET");
    return credfx_fill_most(&g_filled, core_buf_str(&g_template), &store, CRED_AUTHORIZATION_MAX);
}

static void t_viva_basic_equals_the_old_builder_vectors(ctest_t *test) {
    CHECK(test, fill_viva_basic("example-merchant", "example-key", "accounts.example") == CRED_OK);
    CHECK(test, written_whole());
    CHECK(test, credfx_output_is(&g_filled, "Basic ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ=="));
    CHECK(test, fill_viva_basic("fake-client-7", "n0t-a-real-s3cret", "accounts.example") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Basic ZmFrZS1jbGllbnQtNzpuMHQtYS1yZWFsLXMzY3JldA=="));
}

static void t_viva_basic_pads_each_remainder_as_the_old_builder(ctest_t *test) {
    CHECK(test, fill_viva_basic("a", "b", "accounts.example") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Basic YTpi"));
    CHECK(test, fill_viva_basic("ab", "c", "accounts.example") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Basic YWI6Yw=="));
    CHECK(test, fill_viva_basic("abc", "d", "accounts.example") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Basic YWJjOmQ="));
}

static void t_viva_basic_for_the_other_calls_uses_the_merchant_pair(ctest_t *test) {
    credfx_secret secrets[] = {{"VIVA_MERCHANT_ID", "example-merchant", "classic.example", false},
                               {"VIVA_API_KEY", "example-key", "classic.example", false}};
    credfx_store store = {secrets, 2, "classic.example"};
    write_basic("VIVA_MERCHANT_ID", "VIVA_API_KEY");
    CHECK(test, written_whole());
    CHECK(test, credfx_fill_most(&g_filled, core_buf_str(&g_template), &store, CRED_AUTHORIZATION_MAX) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Basic ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ=="));
}

static void t_viva_basic_for_another_host_is_no_secret(ctest_t *test) {
    CHECK(test, fill_viva_basic("fake-client-7", "n0t-a-real-s3cret", "elsewhere.example") == CRED_NO_SECRET);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 0);
    CHECK(test, credfx_zero_after(g_filled.storage, 0, sizeof g_filled.storage));
}

static void write_bearer(uint8_t kind, const char *name) {
    start_writer();
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_literal(&g_writer, view("Bearer "));
    cred_put_name(&g_writer, kind, view(name));
    cred_close(&g_writer);
}

static cred_rc capture_token_answer(size_t token_bytes) {
    size_t used = 0;
    memcpy(g_body, "{\"access_token\":\"", 17);
    used = 17;
    memset(g_body + used, 'T', token_bytes);
    used += token_bytes;
    memcpy(g_body + used, "\",\"expires_in\":3600,\"token_type\":\"Bearer\"}", 42);
    start_writer();
    cred_put_name(&g_writer, CRED_TAKEN, view("access_token"));
    cred_put_plain(&g_writer, CRED_PLAIN_NUMBER, 86400, view("expires_in"));
    return cred_capture(core_buf_str(&g_template), (core_str_t){g_body, used + 42}, &g_captured);
}

static void keep_taken(void) {
    memset(g_taken_value, 0, sizeof g_taken_value);
    memcpy(g_taken_value, g_captured.values[0].ptr, g_captured.values[0].len);
}

static void t_viva_token_answer_gives_the_token_and_its_life(ctest_t *test) {
    CHECK(test, capture_token_answer(16) == CRED_OK);
    CHECK_EQ_U64(test, g_captured.count, 1);
    CHECK(test, core_str_eq(g_captured.names[0], view("access_token")));
    CHECK_EQ_U64(test, g_captured.values[0].len, 16);
    CHECK_EQ_U64(test, g_captured.plain_count, 1);
    CHECK(test, core_str_eq(g_captured.plain_names[0], view("expires_in")));
    CHECK_EQ_U64(test, g_captured.plain_state[0], CRED_PLAIN_GIVEN);
    CHECK_EQ_U64(test, g_captured.plain_number[0], 3600);
}

static void t_a_4096_byte_token_is_sent_as_bearer(ctest_t *test) {
    credfx_secret secrets[] = {{"access_token", g_taken_value, "api.example", true}};
    credfx_store store = {secrets, 1, "api.example"};
    CHECK(test, capture_token_answer(CRED_VALUE_MAX) == CRED_OK);
    keep_taken();
    write_bearer(CRED_TAKEN, "access_token");
    CHECK(test, written_whole());
    CHECK(test, credfx_fill_most(&g_filled, core_buf_str(&g_template), &store, CRED_AUTHORIZATION_MAX) == CRED_OK);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), BEARER_BYTES + CRED_VALUE_MAX);
    CHECK(test, memcmp(g_filled.storage, "Bearer TTTT", 11) == 0);
    store.host = "other.example";
    CHECK(test, credfx_fill_most(&g_filled, core_buf_str(&g_template), &store, CRED_AUTHORIZATION_MAX) == CRED_NO_SECRET);
}

static void write_icash_signature(const char *nonce) {
    cred_open(&g_writer, CRED_HEX_UPPER, 0);
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    cred_put_name(&g_writer, CRED_SECRET, view("ICASH_SECRET"));
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_literal(&g_writer, view(nonce));
    cred_put_name(&g_writer, CRED_SECRET, view("ICASH_WAREHOUSE"));
    cred_put_name(&g_writer, CRED_SECRET, view("ICASH_KEY"));
    close_times(3);
}

static cred_rc fill_icash(const char *secret, const char *nonce, const char *warehouse, const char *key) {
    credfx_secret secrets[] = {{"ICASH_SECRET", secret, "pos.example", false},
                               {"ICASH_WAREHOUSE", warehouse, "pos.example", false},
                               {"ICASH_KEY", key, "pos.example", false}};
    credfx_store store = {secrets, 3, "pos.example"};
    start_writer();
    write_icash_signature(nonce);
    return credfx_fill(&g_filled, core_buf_str(&g_template), &store);
}

static void t_icash_signature_equals_icash_sign_vectors(ctest_t *test) {
    CHECK(test, fill_icash("s3cret", "1764964800", "4711", "k3y") == CRED_OK);
    CHECK(test, written_whole());
    CHECK(test, credfx_output_is(&g_filled, "AA8BF8891293D62535A8B39B3327EE7643E8CC60CEB0657F5F07D5EA8E72EE8A"));
    CHECK(test, fill_icash("inv3nted-icash-secret", "1764000123", "wh-42", "api-key-fake") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "7EEA50027B0E1AA63A7746DEE30534D23167883625889F1DDD6EA0C4D130AD96"));
}

static void put_percent(const char *literal, uint8_t kind, const char *name) {
    cred_put_literal(&g_writer, view(literal));
    cred_open(&g_writer, CRED_PERCENT, 0);
    cred_put_name(&g_writer, kind, view(name));
    cred_close(&g_writer);
}

static void t_icash_login_body_equals_the_form_writer(ctest_t *test) {
    credfx_secret secrets[] = {{"ICASH_SECRET", "inv3nted-icash-secret", "pos.example", false},
                               {"ICASH_WAREHOUSE", "wh 42", "pos.example", false},
                               {"ICASH_KEY", "api-key fake/1", "pos.example", false},
                               {"ICASH_USER", "user+7", "pos.example", false}};
    credfx_store store = {secrets, 4, "pos.example"};
    start_writer();
    put_percent("api_key=", CRED_SECRET, "ICASH_KEY");
    cred_put_literal(&g_writer, view("&nonce=1764000123&signature="));
    write_icash_signature("1764000123");
    put_percent("&WareHouseID=", CRED_SECRET, "ICASH_WAREHOUSE");
    put_percent("&UserID=", CRED_SECRET, "ICASH_USER");
    CHECK(test, written_whole());
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, icash_login_body));
}

static void write_icash_login_rules(void) {
    start_writer();
    cred_put_name(&g_writer, CRED_TAKEN, view("data.session_id"));
    cred_put_plain(&g_writer, CRED_PLAIN_TEXT, 8, view("status"));
    cred_put_plain(&g_writer, CRED_PLAIN_TEXT, 256, view("error_message"));
}

static void t_icash_login_answer_gives_the_session_and_its_status(ctest_t *test) {
    static const char body[] = "{\"status\":\"1\",\"error_message\":\"\",\"data\":{\"user\":\"u1\",\"session_id\":\"Ab12Cd34Ef56\"}}";
    write_icash_login_rules();
    CHECK(test, rules_whole());
    CHECK(test, cred_capture(core_buf_str(&g_template), view(body), &g_captured) == CRED_OK);
    CHECK(test, core_str_eq(g_captured.names[0], view("data.session_id")));
    CHECK(test, core_str_eq(g_captured.values[0], view("Ab12Cd34Ef56")));
    CHECK_EQ_U64(test, g_captured.plain_count, 2);
    CHECK(test, g_captured.plain_state[0] == CRED_PLAIN_GIVEN && core_str_eq(g_captured.plain_text[0], view("1")));
    CHECK(test, g_captured.plain_state[1] == CRED_PLAIN_GIVEN && g_captured.plain_text[1].len == 0);
    CHECK(test, core_str_eq(g_captured.plain_names[1], view("error_message")));
}

static void t_icash_login_refusal_gives_status_and_message_only(ctest_t *test) {
    static const char body[] = "{\"status\":\"0\",\"error_message\":\"Wrong \\\"key\\\" for user\",\"data\":null}";
    write_icash_login_rules();
    CHECK(test, cred_capture(core_buf_str(&g_template), view(body), &g_captured) == CRED_NOT_FOUND);
    CHECK_EQ_U64(test, g_captured.count, 0);
    CHECK(test, g_captured.values[0].ptr == NULL);
    CHECK(test, core_str_eq(g_captured.plain_text[0], view("0")));
    CHECK(test, core_str_eq(g_captured.plain_text[1], view("Wrong \\\"key\\\" for user")));
}

static void t_icash_session_is_sent_back_percent_encoded(ctest_t *test) {
    credfx_secret secrets[] = {{"data.session_id", "Ab12Cd34Ef56", "pos.example", true}};
    credfx_store store = {secrets, 1, "pos.example"};
    start_writer();
    put_percent("ses=", CRED_TAKEN, "data.session_id");
    CHECK(test, written_whole());
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "ses=Ab12Cd34Ef56"));
}

static void t_d1_bearer_is_the_configured_token(ctest_t *test) {
    credfx_secret secrets[] = {{"D1_TOKEN", "fake-d1-token-0123456789", "db.example", false}};
    credfx_store store = {secrets, 1, "db.example"};
    write_bearer(CRED_SECRET, "D1_TOKEN");
    CHECK(test, written_whole());
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Bearer fake-d1-token-0123456789"));
    store.host = "api.example";
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_NO_SECRET);
}

static void write_manage_token(const char *uuid) {
    cred_open(&g_writer, CRED_JSON_STRING, 0);
    cred_open(&g_writer, CRED_BASE64URL, 0);
    cred_open(&g_writer, CRED_TRUNCATE, 18);
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    cred_open(&g_writer, CRED_HEX_DECODE, 0);
    cred_put_name(&g_writer, CRED_SECRET, view("D1_MANAGE_KEY"));
    cred_close(&g_writer);
    cred_put_literal(&g_writer, view(uuid));
    close_times(4);
}

static cred_rc fill_manage(const char *key, const char *uuid) {
    credfx_secret secrets[] = {{"D1_MANAGE_KEY", key, "db.example", false}};
    credfx_store store = {secrets, 1, "db.example"};
    start_writer();
    write_manage_token(uuid);
    return credfx_fill(&g_filled, core_buf_str(&g_template), &store);
}

static void put_token_group(const uint8_t *raw, char *out) {
    uint32_t bits = (uint32_t)raw[0] << 16 | (uint32_t)raw[1] << 8 | raw[2];
    for (size_t letter = 0; letter < 4; letter++) out[letter] = base64url[bits >> (18 - 6 * letter) & 63];
}

static const char *manage_token_quoted(const char *key_hex, const char *uuid) {
    static char text[27];
    uint8_t key[32];
    uint8_t mac[32];
    if (!hmac_hex_decode(key_hex, strlen(key_hex), key)) return "";
    if (!hmac_sha256(key, sizeof key, (const uint8_t *)uuid, strlen(uuid), mac)) return "";
    for (size_t group = 0; group < 6; group++) put_token_group(mac + group * 3, text + 1 + group * 4);
    text[0] = '"';
    text[25] = '"';
    text[26] = '\0';
    return text;
}

static void t_d1_manage_token_equals_d1wire(ctest_t *test) {
    CHECK(test, fill_manage(vector_key, vector_uuid) == CRED_OK);
    CHECK(test, written_whole());
    CHECK(test, credfx_output_is(&g_filled, manage_token_quoted(vector_key, vector_uuid)));
    CHECK(test, fill_manage(invented_key, manage_uuid) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, manage_token_quoted(invented_key, manage_uuid)));
}

static void t_d1_manage_token_sits_in_a_body_run(ctest_t *test) {
    credfx_secret secrets[] = {{"D1_MANAGE_KEY", vector_key, "db.example", false}};
    credfx_store store = {secrets, 1, "db.example"};
    char want[64];
    start_writer();
    cred_put_literal(&g_writer, view("{\"params\":[\"x\","));
    write_manage_token(vector_uuid);
    cred_put_literal(&g_writer, view(",\"en\"]}"));
    CHECK(test, written_whole());
    CHECK(test, credfx_fill(&g_filled, core_buf_str(&g_template), &store) == CRED_OK);
    snprintf(want, sizeof want, "{\"params\":[\"x\",%s,\"en\"]}", manage_token_quoted(vector_key, vector_uuid));
    CHECK(test, credfx_output_is(&g_filled, want));
}

static void t_d1_manage_key_that_is_not_hex_is_malformed(ctest_t *test) {
    CHECK(test, fill_manage("zz112233445566778899aabbccddeeff00112233445566778899aabbccddeeff", vector_uuid) ==
                    CRED_MALFORMED);
    CHECK(test, fill_manage("0011223", vector_uuid) == CRED_MALFORMED);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 0);
    CHECK(test, credfx_zero_after(g_filled.storage, 0, sizeof g_filled.storage));
}

CTEST_SUITE("cred_forms", {"viva_basic_equals_the_old_builder_vectors", t_viva_basic_equals_the_old_builder_vectors},
            {"viva_basic_pads_each_remainder_as_the_old_builder", t_viva_basic_pads_each_remainder_as_the_old_builder},
            {"viva_basic_for_the_other_calls_uses_the_merchant_pair",
             t_viva_basic_for_the_other_calls_uses_the_merchant_pair},
            {"viva_basic_for_another_host_is_no_secret", t_viva_basic_for_another_host_is_no_secret},
            {"viva_token_answer_gives_the_token_and_its_life", t_viva_token_answer_gives_the_token_and_its_life},
            {"a_4096_byte_token_is_sent_as_bearer", t_a_4096_byte_token_is_sent_as_bearer},
            {"icash_signature_equals_icash_sign_vectors", t_icash_signature_equals_icash_sign_vectors},
            {"icash_login_body_equals_the_form_writer", t_icash_login_body_equals_the_form_writer},
            {"icash_login_answer_gives_the_session_and_its_status",
             t_icash_login_answer_gives_the_session_and_its_status},
            {"icash_login_refusal_gives_status_and_message_only", t_icash_login_refusal_gives_status_and_message_only},
            {"icash_session_is_sent_back_percent_encoded", t_icash_session_is_sent_back_percent_encoded},
            {"d1_bearer_is_the_configured_token", t_d1_bearer_is_the_configured_token},
            {"d1_manage_token_equals_d1wire", t_d1_manage_token_equals_d1wire},
            {"d1_manage_token_sits_in_a_body_run", t_d1_manage_token_sits_in_a_body_run},
            {"d1_manage_key_that_is_not_hex_is_malformed", t_d1_manage_key_that_is_not_hex_is_malformed})
