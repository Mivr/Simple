#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/mod/io/catalog/io_catalog.h"

enum { PAYLOAD_BYTES = IO_LINE_BYTES + IO_LINE_MAX + 8 };

static root_console console;
static _Alignas(8) unsigned char payload[PAYLOAD_BYTES];

static evhost_delivery line_of(const char *text, uint8_t stream, uint32_t extra) {
    io_line fixed = {.bytes = (uint16_t)strlen(text), .stream = stream};
    evhost_delivery delivery = {.system = FX_FRONT, .head = {.kind = FX_LINE}, .payload = payload};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memcpy(payload + IO_LINE_BYTES, text, fixed.bytes);
    delivery.head.len = (uint32_t)(IO_LINE_BYTES + fixed.bytes + extra);
    return delivery;
}

static drv console_driver(void) {
    root_fx_reset();
    root_console_init(&console, &fx_world);
    return root_console_driver(&console);
}

static void t_a_line_goes_to_its_stream(ctest_t *test) {
    drv driver = console_driver();
    evhost_delivery delivery = line_of("ready", IO_STREAM_OUT, 0);
    CHECK(test, driver.take(driver.self, &delivery));
    delivery = line_of("trouble", IO_STREAM_ERROR, 3);
    CHECK(test, driver.take(driver.self, &delivery));
    CHECK_EQ_U64(test, fx_line_count(), 2);
    CHECK(test, !fx_line_at(0)->error);
    CHECK_EQ_STR(test, fx_line_at(0)->text, "ready");
    CHECK(test, fx_line_at(1)->error);
    CHECK_EQ_STR(test, fx_line_at(1)->text, "trouble");
}

static void t_a_line_given_again_is_dropped(ctest_t *test) {
    drv driver = console_driver();
    evhost_delivery delivery = line_of("twice", IO_STREAM_OUT, 0);
    delivery.again = true;
    CHECK(test, driver.take(driver.self, &delivery));
    CHECK_EQ_U64(test, fx_line_count(), 0);
}

static void t_a_malformed_line_is_dropped(ctest_t *test) {
    drv driver = console_driver();
    evhost_delivery delivery = line_of("short", IO_STREAM_OUT, 0);
    delivery.head.len = IO_LINE_BYTES - 1u;
    CHECK(test, driver.take(driver.self, &delivery));
    delivery = line_of("short", IO_STREAM_OUT, 0);
    delivery.head.len -= 1u;
    CHECK(test, driver.take(driver.self, &delivery));
    delivery = line_of("odd", 3, 0);
    CHECK(test, driver.take(driver.self, &delivery));
    delivery = line_of("none", 0, 0);
    CHECK(test, driver.take(driver.self, &delivery));
    delivery = line_of("gone", IO_STREAM_OUT, 0);
    delivery.payload = NULL;
    CHECK(test, driver.take(driver.self, &delivery));
    CHECK(test, driver.take(driver.self, NULL));
    CHECK_EQ_U64(test, fx_line_count(), 0);
}

static void t_a_line_longer_than_the_limit_is_dropped(ctest_t *test) {
    static char text[IO_LINE_MAX + 2];
    drv driver = console_driver();
    evhost_delivery delivery;
    memset(text, 'z', IO_LINE_MAX + 1u);
    delivery = line_of(text, IO_STREAM_OUT, 0);
    CHECK(test, driver.take(driver.self, &delivery));
    CHECK_EQ_U64(test, fx_line_count(), 0);
    text[IO_LINE_MAX] = '\0';
    delivery = line_of(text, IO_STREAM_OUT, 0);
    CHECK(test, driver.take(driver.self, &delivery));
    CHECK_EQ_U64(test, fx_line_count(), 1);
}

static void t_the_console_never_waits_or_works(ctest_t *test) {
    drv driver = console_driver();
    drv_turn turn;
    memset(&turn, 0, sizeof turn);
    CHECK_EQ_U64(test, driver.idle_ms(driver.self), UINT32_MAX);
    CHECK(test, !driver.busy(driver.self));
    driver.turn(driver.self, &turn);
    CHECK_EQ_U64(test, fx_line_count(), 0);
}

CTEST_SUITE("root_console",
            {"a_line_goes_to_its_stream", t_a_line_goes_to_its_stream},
            {"a_line_given_again_is_dropped", t_a_line_given_again_is_dropped},
            {"a_malformed_line_is_dropped", t_a_malformed_line_is_dropped},
            {"a_line_longer_than_the_limit_is_dropped", t_a_line_longer_than_the_limit_is_dropped},
            {"the_console_never_waits_or_works", t_the_console_never_waits_or_works})
