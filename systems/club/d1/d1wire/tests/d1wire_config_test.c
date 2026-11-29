#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { JDOM_ROOM = 262144 };

static _Alignas(64) uint8_t g_jdom[JDOM_ROOM];

static const char path_want[] =
    "/client/v4/accounts/0123456789abcdef0123456789abcdef/d1/database/4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b/query";

static club_net_wanted_t events_page_0(void) {
    d1_arg_page_t page;
    memset(&page, 0, sizeof page);
    page.flags = D1_PAGE_GAPS_OK;
    return d1fx_wanted(D1_OP_EVENTS, &page, sizeof page);
}

static bool builds_with(size_t key, const char *value) {
    club_net_wanted_t wanted = events_page_0();
    club_request_t request, untouched;
    bool built;
    d1fx_reset();
    d1fx_config_values()->value[key] = value;
    memset(&request, 0xA5, sizeof request);
    untouched = request;
    built = d1fx_build(&wanted, &request);
    return built || memcmp(&request, &untouched, sizeof request) != 0;
}

static void expect_text(ctest_t *t, core_str_t got, const char *want) {
    CHECK_EQ_MEM(t, got.ptr, got.len, want, strlen(want));
}

static void t_every_valid_key_gives_the_fixed_request_shape(ctest_t *t) {
    club_net_wanted_t wanted = events_page_0();
    club_request_t request;
    d1fx_reset();
    CHECK(t, d1fx_build(&wanted, &request));
    expect_text(t, request.method, "POST");
    expect_text(t, request.host, "api.cloudflare.com");
    expect_text(t, request.path, path_want);
    expect_text(t, request.content_type, "application/json");
    expect_text(t, request.authorization, "Bearer example-token-not-real");
}

static void t_the_body_parses_with_jdom_and_carries_the_fixed_statement(ctest_t *t) {
    club_net_wanted_t wanted = events_page_0();
    club_request_t request;
    core_arena_t arena;
    const json_value_t *root = NULL;
    core_str_t sql = {NULL, 0}, param = {NULL, 0};
    size_t offset = 0;
    d1fx_reset();
    CHECK(t, d1fx_build(&wanted, &request));
    CHECK(t, core_arena_init(&arena, g_jdom, sizeof g_jdom));
    CHECK_EQ_I64(t, json_parse(&arena, request.body, NULL, &root, &offset), JSON_OK);
    CHECK(t, json_get_str(json_obj_get(root, d1fx_str("sql")), &sql));
    CHECK_EQ_MEM(t, sql.ptr, sql.len, d1fx_sql_events, strlen(d1fx_sql_events));
    CHECK_EQ_U64(t, json_len(json_obj_get(root, d1fx_str("params"))), 1);
    CHECK(t, json_get_str(json_at(json_obj_get(root, d1fx_str("params")), 0), &param));
    CHECK_EQ_U64(t, param.len, 0);
}

static void t_only_upper_case_keys_without_dots_are_asked(ctest_t *t) {
    club_net_wanted_t wanted = events_page_0();
    club_request_t request;
    d1fx_config_t *values;
    d1fx_reset();
    values = d1fx_config_values();
    CHECK(t, d1fx_build(&wanted, &request));
    CHECK_EQ_U64(t, values->n_asked, D1FX_KEYS);
    for (size_t pos = 0; pos < values->n_asked; pos++) {
        for (size_t byte = 0; byte < values->asked[pos].len; byte++) {
            char letter = values->asked[pos].ptr[byte];
            CHECK(t, (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '_');
        }
    }
}

static void t_each_missing_required_key_builds_nothing(ctest_t *t) {
    CHECK(t, !builds_with(D1FX_ACCOUNT, NULL));
    CHECK(t, !builds_with(D1FX_DATABASE, NULL));
    CHECK(t, !builds_with(D1FX_TOKEN, NULL));
    CHECK(t, !builds_with(D1FX_MANAGE_KEY, NULL));
    CHECK(t, builds_with(D1FX_BRAND_1, NULL));
}

static void t_an_account_that_is_not_32_lower_hex_digits_builds_nothing(ctest_t *t) {
    CHECK(t, !builds_with(D1FX_ACCOUNT, "0123456789abcdef0123456789abcde"));
    CHECK(t, !builds_with(D1FX_ACCOUNT, "0123456789abcdef0123456789abcdef0"));
    CHECK(t, !builds_with(D1FX_ACCOUNT, "0123456789ABCDEF0123456789abcdef"));
    CHECK(t, !builds_with(D1FX_ACCOUNT, "0123456789abcdef0123456789abcdeg"));
}

static void t_a_database_that_is_not_a_lower_case_uuid_builds_nothing(ctest_t *t) {
    CHECK(t, !builds_with(D1FX_DATABASE, "4F1E2D3C-5B6A-4978-8A9B-0C1D2E3F4A5B"));
    CHECK(t, !builds_with(D1FX_DATABASE, "4f1e2d3c5b6a49788a9b0c1d2e3f4a5b"));
    CHECK(t, !builds_with(D1FX_DATABASE, "{4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b}"));
}

static void t_a_token_with_a_space_a_control_or_513_bytes_builds_nothing(ctest_t *t) {
    CHECK(t, !builds_with(D1FX_TOKEN, "example token"));
    CHECK(t, !builds_with(D1FX_TOKEN, "example\x7ftoken"));
    CHECK(t, !builds_with(D1FX_TOKEN, "example\ttoken"));
    CHECK(t, !builds_with(D1FX_TOKEN, d1fx_repeat("t", 513)));
    CHECK(t, builds_with(D1FX_TOKEN, d1fx_repeat("t", 512)));
}

static void t_a_manage_key_that_is_not_64_hex_digits_builds_nothing(ctest_t *t) {
    CHECK(t, !builds_with(D1FX_MANAGE_KEY, "00112233445566778899aabbccddeeff00112233445566778899aabbccddeef"));
    CHECK(t, !builds_with(D1FX_MANAGE_KEY, "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff0"));
    CHECK(t, !builds_with(D1FX_MANAGE_KEY, "00112233445566778899aabbccddeeff00112233445566778899aabbccddeexx"));
    CHECK(t, builds_with(D1FX_MANAGE_KEY, "00112233445566778899AABBCCDDEEFF00112233445566778899aabbccddeeff"));
}

static void t_a_bad_brand_builds_nothing(ctest_t *t) {
    CHECK(t, !builds_with(D1FX_BRAND_1, "6A7B8C9D-0E1F-4A2B-8C3D-4E5F6A7B8C9D https://club.example/events Club"));
    CHECK(t, !builds_with(D1FX_BRAND_1, "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d https://club.example/events"));
    CHECK(t, !builds_with(D1FX_BRAND_1, "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d  Club"));
    CHECK(t, !builds_with(D1FX_BRAND_1, "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d https://club.example/ Club\x01"));
    CHECK(t, !builds_with(D1FX_BRAND_1, "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d https://club.example/ Club\x7f"));
    CHECK(t, !builds_with(D1FX_BRAND_1, "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d https://club.example/ \xff"));
    CHECK(t, !builds_with(D1FX_BRAND_1, "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d https://club.example/ "));
    CHECK(t, !builds_with(D1FX_BRAND_1, "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d,https://club.example/ Club"));
}

static const char *brand_value(size_t url_bytes, size_t name_bytes) {
    static char value[2][160];
    static size_t next;
    char *pos = value[next++ % 2];
    memset(pos, 0, sizeof value[0]);
    memcpy(pos, "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d ", 37);
    memcpy(pos + 37, d1fx_repeat("u", url_bytes), url_bytes);
    pos[37 + url_bytes] = ' ';
    memcpy(pos + 38 + url_bytes, d1fx_repeat("n", name_bytes), name_bytes);
    return pos;
}

static void t_brand_limits_are_forty_url_bytes_and_twenty_eight_name_bytes(ctest_t *t) {
    CHECK(t, builds_with(D1FX_BRAND_1, brand_value(40, 28)));
    CHECK(t, builds_with(D1FX_BRAND_1, brand_value(1, 1)));
    CHECK(t, !builds_with(D1FX_BRAND_1, brand_value(41, 28)));
    CHECK(t, !builds_with(D1FX_BRAND_1, brand_value(40, 29)));
}

static void t_two_brands_with_one_uuid_build_nothing(ctest_t *t) {
    club_net_wanted_t wanted = events_page_0();
    club_request_t request;
    d1fx_reset();
    d1fx_config_values()->value[D1FX_BRAND_1 + 5] = "6a7b8c9d-0e1f-4a2b-8c3d-4e5f6a7b8c9d https://other.example Other";
    CHECK(t, !d1fx_build(&wanted, &request));
}

static void t_the_session_holds_the_brands_in_slot_order(ctest_t *t) {
    club_net_wanted_t wanted = events_page_0();
    club_request_t request;
    d1wire_session_t *session;
    d1fx_reset();
    d1fx_config_values()->value[D1FX_BRAND_1] = NULL;
    d1fx_config_values()->value[D1FX_BRAND_1 + 3] = d1fx_brand_1;
    CHECK(t, d1fx_build(&wanted, &request));
    session = d1fx_session();
    CHECK_EQ_U64(t, session->n_brands, 2);
    CHECK_EQ_U64(t, session->brand[0].brand.brand, 2);
    CHECK_EQ_STR(t, session->brand[0].brand.name, "Пример Бар");
    CHECK_EQ_U64(t, session->brand[1].brand.brand, 4);
    CHECK_EQ_STR(t, session->brand[1].brand.url_base, "https://club.example/events");
    CHECK_EQ_STR(t, session->brand[1].brand.name, "Example Club");
}

static void t_no_secret_reaches_the_session(ctest_t *t) {
    club_net_wanted_t wanted = events_page_0();
    club_request_t request;
    const uint8_t *bytes = (const uint8_t *)d1fx_session();
    d1fx_reset();
    CHECK(t, d1fx_build(&wanted, &request));
    CHECK(t, !d1fx_contains(bytes, sizeof(d1wire_session_t), d1fx_token));
    CHECK(t, !d1fx_contains(bytes, sizeof(d1wire_session_t), "00112233"));
    CHECK(t, !d1fx_contains(bytes, sizeof(d1wire_session_t), "01234567"));
}

CTEST_SUITE("d1wire_config",
            {"every_valid_key_gives_the_fixed_request_shape", t_every_valid_key_gives_the_fixed_request_shape},
            {"the_body_parses_with_jdom_and_carries_the_fixed_statement",
             t_the_body_parses_with_jdom_and_carries_the_fixed_statement},
            {"only_upper_case_keys_without_dots_are_asked", t_only_upper_case_keys_without_dots_are_asked},
            {"each_missing_required_key_builds_nothing", t_each_missing_required_key_builds_nothing},
            {"an_account_that_is_not_32_lower_hex_digits_builds_nothing",
             t_an_account_that_is_not_32_lower_hex_digits_builds_nothing},
            {"a_database_that_is_not_a_lower_case_uuid_builds_nothing",
             t_a_database_that_is_not_a_lower_case_uuid_builds_nothing},
            {"a_token_with_a_space_a_control_or_513_bytes_builds_nothing",
             t_a_token_with_a_space_a_control_or_513_bytes_builds_nothing},
            {"a_manage_key_that_is_not_64_hex_digits_builds_nothing",
             t_a_manage_key_that_is_not_64_hex_digits_builds_nothing},
            {"a_bad_brand_builds_nothing", t_a_bad_brand_builds_nothing},
            {"brand_limits_are_forty_url_bytes_and_twenty_eight_name_bytes",
             t_brand_limits_are_forty_url_bytes_and_twenty_eight_name_bytes},
            {"two_brands_with_one_uuid_build_nothing", t_two_brands_with_one_uuid_build_nothing},
            {"the_session_holds_the_brands_in_slot_order", t_the_session_holds_the_brands_in_slot_order},
            {"no_secret_reaches_the_session", t_no_secret_reaches_the_session})
