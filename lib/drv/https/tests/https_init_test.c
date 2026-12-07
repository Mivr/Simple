#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static https spare;
static unsigned char payload[FX_PAYLOAD_BYTES];

static bool refused(const https_config *config) {
    memset(&spare, 0x5A, sizeof spare);
    if (https_init(&spare, config)) return false;
    return spare.inlet.host == NULL && spare.count == 0;
}

static https_config config_without(uint32_t part) {
    https_config config = https_fx_config();
    if (part == 0) config.host = NULL;
    if (part == 1) config.secrets = NULL;
    if (part == 2) config.blobs = NULL;
    if (part == 3) config.transport.exchange = NULL;
    if (part == 4) config.mono.ops = NULL;
    if (part == 5) config.wall.ops = NULL;
    if (part == 6) config.kinds = NULL;
    return config;
}

static void t_a_config_missing_a_part_is_refused(ctest_t *test) {
    https_config config;
    CHECK(test, https_fx_start());
    CHECK(test, !https_init(NULL, &(https_config){0}));
    CHECK(test, refused(NULL));
    for (uint32_t part = 0; part < 7; part++) {
        config = config_without(part);
        CHECK(test, refused(&config));
    }
    config = https_fx_config();
    CHECK(test, https_init(&spare, &config));
    CHECK_EQ_U64(test, sizeof(https), 3002376);
}

static void t_kinds_rows_are_checked(ctest_t *test) {
    https_config config;
    CHECK(test, https_fx_start());
    config = https_fx_config();
    config.kind_count = 0;
    CHECK(test, refused(&config));
    config.kind_count = HTTPS_SYSTEMS + 1u;
    CHECK(test, refused(&config));
    https_fx_kinds[1] = https_fx_kinds[0];
    config = https_fx_config();
    CHECK(test, refused(&config));
    https_fx_kinds[1] = (https_kinds){.system = 1, .answered_kind = FIRST_ANSWERED, .stored_kind = FIRST_STORED};
    CHECK(test, https_init(&spare, &config));
    https_fx_kinds[1] = (https_kinds){.system = EV_MAX_SYSTEMS, .answered_kind = FIRST_ANSWERED, .stored_kind = FIRST_STORED};
    CHECK(test, refused(&config));
    https_fx_kinds[1] = (https_kinds){.system = DESK, .answered_kind = SECOND_ANSWERED, .stored_kind = FIRST_STORED};
    CHECK(test, refused(&config));
    https_fx_kinds[1] = (https_kinds){.system = DESK, .answered_kind = SECOND_ANSWERED, .stored_kind = SECOND_ANSWERED};
    CHECK(test, refused(&config));
    https_fx_kinds[1] = (https_kinds){.system = DESK, .answered_kind = SECOND_ANSWERED, .stored_kind = SECOND_STORED, .reserved = 1};
    CHECK(test, refused(&config));
}

static void t_a_driver_never_initialised_does_nothing(ctest_t *test) {
    drv port = https_driver(&spare);
    drv_turn turn = {.starts = 1};
    fx_call call;
    memset(&spare, 0, sizeof spare);
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 1);
    (void)https_fx_request(&call, payload);
    CHECK(test, !port.take(port.self, &(evhost_delivery){.system = DESK, .head = {.len = 80, .kind = FIRST_REQUEST},
                                                         .payload = payload}));
    CHECK(test, !port.take(NULL, NULL));
    CHECK(test, !port.busy(port.self) && !port.busy(NULL));
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
    port.turn(port.self, &turn);
    port.turn(NULL, &turn);
    CHECK_EQ_U64(test, spare.count, 0);
}

static void t_a_request_no_row_names_is_dropped_with_a_line(ctest_t *test) {
    fx_call call;
    const char *lines;
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 2);
    fx_lines_begin();
    CHECK(test, fx_take(STRAY_REQUEST, &call, false));
    CHECK(test, fx_take_bytes(FIRST_REQUEST, payload, OUTCALL_REQUEST_BYTES - 1u, false));
    CHECK(test, fx_take_bytes(FIRST_REQUEST, NULL, 0, false));
    lines = fx_lines_end();
    CHECK(test, strstr(lines, "https: a request of system 0 kind 12288 was dropped: no kinds row names its subsystem\n") != NULL);
    CHECK(test, strstr(lines, "https: a request of system 0 kind 4096 was dropped: it is not an outcall request\n") != NULL);
    CHECK_EQ_U64(test, fx_driver.count, 0);
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_books[FIRST].answered + fx_books[SECOND].answered, 0);
}

static void t_a_request_whose_parts_do_not_add_up_is_answered_no_secret(ctest_t *test) {
    fx_call call;
    uint32_t len;
    const char *lines;
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 3);
    len = https_fx_request(&call, payload);
    payload[len] = 'x';
    fx_lines_begin();
    CHECK(test, fx_take_bytes(FIRST_REQUEST, payload, len + 1u, false));
    https_fx_turn();
    lines = fx_lines_end();
    CHECK(test, https_fx_run());
    CHECK(test, fx_answer_is(FIRST, HTTPS_NO_SECRET, 0));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->go_seq, 3);
    CHECK_EQ_U64(test, fx_wire.exchanges, 0);
    CHECK_EQ_STR(test, lines, "https: a request of system 0 is malformed; answered as no secret\n");
}

static void t_an_answer_due_while_another_is_held_is_dropped_with_a_line(ctest_t *test) {
    fx_call call;
    const char *lines;
    CHECK(test, https_fx_start());
    fx_next = fx_ok(204, "");
    for (uint32_t index = 0; index < FX_INBOX_INPUTS + 1u; index++) {
        call = fx_get("alpha.example", 10 + index);
        CHECK(test, fx_take(FIRST_REQUEST, &call, false));
        https_fx_turn();
    }
    CHECK(test, drv_inlet_holding(&fx_driver.inlet));
    call = fx_get("alpha.example", 20);
    fx_lines_begin();
    CHECK(test, fx_take(FIRST_REQUEST, &call, true));
    lines = fx_lines_end();
    CHECK_EQ_STR(test, lines, "https: a request of system 0 kind 4096 was dropped: its answer found another answer held\n");
    CHECK(test, https_fx_run());
    https_fx_turn();
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_books[FIRST].answered, FX_INBOX_INPUTS + 1u);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->go_seq, 10 + FX_INBOX_INPUTS);
}

CTEST_SUITE("https_init",
            {"a_config_missing_a_part_is_refused", t_a_config_missing_a_part_is_refused},
            {"kinds_rows_are_checked", t_kinds_rows_are_checked},
            {"a_driver_never_initialised_does_nothing", t_a_driver_never_initialised_does_nothing},
            {"a_request_no_row_names_is_dropped_with_a_line", t_a_request_no_row_names_is_dropped_with_a_line},
            {"a_request_whose_parts_do_not_add_up_is_answered_no_secret",
             t_a_request_whose_parts_do_not_add_up_is_answered_no_secret},
            {"an_answer_due_while_another_is_held_is_dropped_with_a_line",
             t_an_answer_due_while_another_is_held_is_dropped_with_a_line})
