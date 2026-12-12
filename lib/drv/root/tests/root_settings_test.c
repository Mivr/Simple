#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

typedef struct setting_seen {
    uint32_t checks;
    uint32_t makes;
    uint64_t issuers_seen;
    uint8_t verdict;
    uint32_t length;
} setting_seen;

static setting_seen seen;
static root_setting rows[6];

static uint8_t make_note(root_setting_job *job) {
    signin_issuer fixed = {.host_bytes = 0};
    core_str_t value = secrets_local(job->store, core_str_from_cstr("DESK_NOTE"));
    if (value.len == 3 && memcmp(value.ptr, "bad", 3) == 0) {
        memcpy(job->problem, "DESK_NOTE is not good", 22);
        return ROOT_SETTING_REFUSED;
    }
    if (job->state == NULL) {
        seen.checks++;
        return ROOT_SETTING_POST;
    }
    seen.makes++;
    seen.issuers_seen = ((const fx_book *)job->state)->issuers;
    memcpy(job->payload, &fixed, sizeof fixed);
    job->length = seen.length != 0 ? seen.length : (uint32_t)sizeof fixed;
    return seen.verdict;
}

static void use_settings(uint16_t count, const char *note) {
    static char text[512];
    static const char access[] = "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n"
                                  "ACCESS_READER_CLIENT_ID=demo-reader\nACCESS_MODE=enforce\nDESK_NOTE=";
    root_fx_reset();
    memset(&seen, 0, sizeof seen);
    seen.verdict = ROOT_SETTING_POST;
    for (uint32_t index = 0; index < 6u; index++) {
        rows[index] = (root_setting){.make = make_note, .selector = "desk.book", .state_bytes = sizeof(fx_book),
                                     .system = FX_FRONT, .kind = FX_ISSUER};
    }
    strcpy(text, access);
    strcat(text, note);
    strcat(text, "\n");
    (void)fx_write_credentials(text);
    fx_config.settings = rows;
    fx_config.setting_count = count;
}

static void t_a_posted_setting_is_folded_after_the_issuer(ctest_t *test) {
    use_settings(1, "fine");
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, seen.checks, 1);
    CHECK_EQ_U64(test, seen.makes, 1);
    CHECK_EQ_U64(test, seen.issuers_seen, 0);
    CHECK_EQ_U64(test, fx_front.book.issuers, 2);
}

static void t_a_setting_equal_to_its_state_posts_nothing(ctest_t *test) {
    use_settings(2, "fine");
    seen.verdict = ROOT_SETTING_SAME;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, seen.checks, 2);
    CHECK_EQ_U64(test, seen.makes, 2);
    CHECK_EQ_U64(test, fx_front.book.issuers, 1);
}

static void t_a_restart_makes_against_the_replayed_state(ctest_t *test) {
    use_settings(1, "fine");
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    memset(&fx_front, 0, sizeof fx_front);
    seen.verdict = ROOT_SETTING_SAME;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, seen.makes, 2);
    CHECK_EQ_U64(test, seen.issuers_seen, 2);
    CHECK_EQ_U64(test, fx_front.book.issuers, 3);
}

static void t_a_refused_value_stops_the_start_before_any_place_opens(ctest_t *test) {
    use_settings(1, "bad");
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line_at(0)->text, "demo: the configuration value is invalid: DESK_NOTE is not good");
    CHECK_EQ_U64(test, fx_opens, 1);
    CHECK_EQ_U64(test, fx_lock_acquires, 0);
    CHECK(test, fx_store_zero());
    CHECK_EQ_U64(test, fx_turns, 0);
    CHECK_EQ_U64(test, seen.makes, 0);
    CHECK(test, !fx_said("serving"));
    CHECK(test, !fx_data_has("events.raw"));
}

static void t_a_refusal_against_the_state_stops_the_start(ctest_t *test) {
    use_settings(1, "fine");
    seen.verdict = ROOT_SETTING_REFUSED;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the configuration value is invalid: "));
    CHECK(test, !fx_said("serving"));
    use_settings(1, "fine");
    seen.verdict = 7;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    use_settings(1, "fine");
    seen.length = 1025;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, fx_front.book.issuers, 0);
}

static void t_an_unreadable_setting_state_stops_the_start(ctest_t *test) {
    use_settings(1, "fine");
    rows[0].selector = "desk.none";
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the configuration state cannot be read: desk.none"));
    use_settings(1, "fine");
    rows[0].state_bytes = sizeof(fx_book) + 1u;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the configuration state cannot be read: desk.book"));
}

static void t_the_setting_limits_and_verdicts_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, ROOT_SETTINGS, 5);
    CHECK_EQ_U64(test, ROOT_SETTING_BYTES, 1024);
    CHECK_EQ_U64(test, ROOT_SETTING_SAME, 0);
    CHECK_EQ_U64(test, ROOT_SETTING_POST, 1);
    CHECK_EQ_U64(test, ROOT_SETTING_REFUSED, 2);
}

static void t_an_unsound_setting_list_is_an_invalid_root_configuration(ctest_t *test) {
    use_settings(6, "fine");
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("root: the root configuration is invalid"));
    use_settings(1, "fine");
    fx_config.settings = NULL;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    use_settings(1, "fine");
    rows[0].make = NULL;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    use_settings(1, "fine");
    rows[0].selector = NULL;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    use_settings(0, "fine");
    fx_config.settings = NULL;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, seen.checks, 0);
    use_settings(5, "fine");
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_front.book.issuers, 6);
}

CTEST_SUITE("root_settings",
            {"a_posted_setting_is_folded_after_the_issuer", t_a_posted_setting_is_folded_after_the_issuer},
            {"a_setting_equal_to_its_state_posts_nothing", t_a_setting_equal_to_its_state_posts_nothing},
            {"a_restart_makes_against_the_replayed_state", t_a_restart_makes_against_the_replayed_state},
            {"a_refused_value_stops_the_start_before_any_place_opens",
             t_a_refused_value_stops_the_start_before_any_place_opens},
            {"a_refusal_against_the_state_stops_the_start", t_a_refusal_against_the_state_stops_the_start},
            {"an_unreadable_setting_state_stops_the_start", t_an_unreadable_setting_state_stops_the_start},
            {"an_unsound_setting_list_is_an_invalid_root_configuration",
             t_an_unsound_setting_list_is_an_invalid_root_configuration},
            {"the_setting_limits_and_verdicts_are_fixed", t_the_setting_limits_and_verdicts_are_fixed})
