#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

enum { CASE_CLOCK_FROM = 1700000000, CASE_CLOCK_TO = 1900000000, TOKEN_LEAST = 200, TEXT_BYTES = 1024 };

static bool has(core_str_t text, const char *part) {
    return core_str_find(text, core_str_from_cstr(part)) != CORE_NPOS;
}

static void t_every_caller_token_is_found_by_name(ctest_t *test) {
    char name[] = "caller00";
    for (uint32_t number = 1; number <= 16; number++) {
        core_str_t token;
        name[6] = (char)('0' + number / 10u);
        name[7] = (char)('0' + number % 10u);
        token = hostsim_token(name);
        CHECK(test, token.len > TOKEN_LEAST);
        CHECK(test, core_str_starts_with(token, core_str_from_cstr("eyJ")));
        CHECK(test, !has(token, " ") && !has(token, "\n"));
    }
    CHECK(test, !core_str_eq(hostsim_token("caller01"), hostsim_token("caller02")));
}

static void t_an_unknown_token_name_is_empty(ctest_t *test) {
    CHECK_EQ_U64(test, hostsim_token("caller99").len, 0);
    CHECK_EQ_U64(test, hostsim_token("caller0").len, 0);
    CHECK_EQ_U64(test, hostsim_token(NULL).len, 0);
    CHECK(test, hostsim_token("expired").len > TOKEN_LEAST);
}

static void t_the_settings_are_the_fixture_configs(ctest_t *test) {
    CHECK(test, core_str_eq(hostsim_issuer_host(), core_str_from_cstr("sign-in.example.com")));
    CHECK(test, core_str_eq(hostsim_setting("issuer"), core_str_from_cstr("https://sign-in.example.com")));
    CHECK(test, core_str_eq(hostsim_setting("kid"), core_str_from_cstr("7e3b19c4")));
    CHECK_EQ_U64(test, hostsim_setting("nothing").len, 0);
    CHECK(test, has(hostsim_jwks(), "\"kid\": \"7e3b19c4\""));
}

static void t_the_default_credentials_name_the_fixture_issuer(ctest_t *test) {
    static char text[TEXT_BYTES];
    ports_kfs_t files;
    size_t got = 0;
    core_str_t read;
    CHECK(test, fix_init());
    files = hostsim_files(&fix_sim, HOSTSIM_PLACE_SECRETS);
    CHECK_EQ_I64(test, files.ops->read_at(files.ctx, core_str_from_cstr("credentials"), 0, text, sizeof text, &got),
                 PORTS_KFS_OK);
    read = (core_str_t){text, got};
    CHECK(test, has(read, "ACCESS_ISSUER=https://sign-in.example.com\n"));
    CHECK(test, has(read, "ACCESS_AUDIENCE=3a9f0c71d2e84b65a0f1c3d5e7b92864\n"));
    CHECK(test, has(read, "ACCESS_READER_CLIENT_ID=9c4e2b7a1d3f58e60a7b4c2d9e1f3a58.access\n"));
    CHECK(test, has(read, "ACCESS_MODE=enforce\n"));
}

static void t_the_wall_clock_starts_inside_the_case_clock(ctest_t *test) {
    ports_wall_time_t now;
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_sim.world.wall.ops->now_utc(fix_sim.world.wall.ctx, &now), PORTS_WALL_OK);
    CHECK(test, now.sec >= CASE_CLOCK_FROM && now.sec <= CASE_CLOCK_TO);
    hostsim_wall_set(&fix_sim, CASE_CLOCK_FROM);
    CHECK_EQ_I64(test, fix_sim.world.wall.ops->now_utc(fix_sim.world.wall.ctx, &now), PORTS_WALL_OK);
    CHECK_EQ_I64(test, now.sec, CASE_CLOCK_FROM);
}

static void t_a_token_before_any_key_is_no_keys(ctest_t *test) {
    uint32_t client;
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    client = fix_call(hostsim_now(&fix_sim), "caller01");
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_answer_has(client, "present 1 verdict 05"));
    CHECK_EQ_U64(test, fix_book_of()->signed_in, 0);
    CHECK_EQ_U64(test, fix_keys()->age_known, 0);
}

CTEST_SUITE("hostsim_keys", {"every_caller_token_is_found_by_name", t_every_caller_token_is_found_by_name},
            {"an_unknown_token_name_is_empty", t_an_unknown_token_name_is_empty},
            {"the_settings_are_the_fixture_configs", t_the_settings_are_the_fixture_configs},
            {"the_default_credentials_name_the_fixture_issuer", t_the_default_credentials_name_the_fixture_issuer},
            {"the_wall_clock_starts_inside_the_case_clock", t_the_wall_clock_starts_inside_the_case_clock},
            {"a_token_before_any_key_is_no_keys", t_a_token_before_any_key_is_no_keys})
