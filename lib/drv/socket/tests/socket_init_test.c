#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

static sock spare;
static sock_config config;
static plis_t spare_listener;
static const sock blank;

static bool spare_is_blank(void) {
    return memcmp(&spare, &blank, sizeof spare) == 0;
}

static void refused(ctest_t *test) {
    memset(&spare, 0x5A, sizeof spare);
    CHECK(test, !sock_init(&spare, &config));
    CHECK(test, spare_is_blank());
    config = socket_kit_config();
}

static void init_refuses_a_missing_or_wrong_part_and_leaves_the_driver_zero(ctest_t *test) {
    socket_kit_reset();
    config = socket_kit_config();
    CHECK(test, !sock_init(NULL, &config));
    memset(&spare, 0x5A, sizeof spare);
    CHECK(test, !sock_init(&spare, NULL));
    CHECK(test, spare_is_blank());
    config.host = NULL;
    refused(test);
    config.listener = NULL;
    refused(test);
    config.mono.ops = NULL;
    refused(test);
    config.wall.ops = NULL;
    refused(test);
    config.kinds.system = EV_MAX_SYSTEMS;
    refused(test);
    config.kinds.received_kind = EV_KIND_STARTED;
    refused(test);
    config.kinds.refused_kind = EV_KIND_STEP_REFUSED;
    refused(test);
    config.kinds.closed_kind = config.kinds.received_kind;
    refused(test);
    config.kinds.refused_kind = config.kinds.closed_kind;
    refused(test);
}

static void the_last_system_and_any_distinct_kinds_are_taken(ctest_t *test) {
    socket_kit_reset();
    config = socket_kit_config();
    config.kinds = (sock_kinds){.system = EV_MAX_SYSTEMS - 1u, .received_kind = 2, .refused_kind = 3, .closed_kind = 65535};
    CHECK(test, sock_init(&spare, &config));
    CHECK_EQ_U64(test, spare.config.kinds.system, EV_MAX_SYSTEMS - 1u);
    CHECK(test, spare.inlet.host == config.host);
    CHECK(test, spare.inlet.bytes == spare.held);
    CHECK_EQ_U64(test, spare.inlet.capacity, SOCK_EVENT_BYTES);
    CHECK_EQ_U64(test, spare.starts, 0);
    CHECK_EQ_U64(test, spare.counter, 0);
}

static void listen_reports_the_bound_port_once(ctest_t *test) {
    uint16_t port = 0;
    socket_kit_reset();
    config = socket_kit_config();
    config.listener = &spare_listener;
    CHECK(test, plis_init(&spare_listener, net_sys(), NULL));
    memset(&spare, 0, sizeof spare);
    CHECK(test, !sock_listen(&spare, &port));
    CHECK(test, sock_init(&spare, &config));
    CHECK(test, !sock_listen(&spare, NULL));
    CHECK(test, !sock_listen(NULL, &port));
    CHECK(test, sock_listen(&spare, &port));
    CHECK_EQ_U64(test, port, 18080);
    CHECK(test, !sock_listen(&spare, &port));
}

static void an_uninitialised_driver_takes_everything_and_does_nothing(ctest_t *test) {
    evhost_delivery delivery;
    drv_turn turn = {.wait_ms = 50, .starts = 1, .accept = true};
    drv port;
    memset(&spare, 0, sizeof spare);
    memset(&delivery, 0, sizeof delivery);
    port = sock_driver(&spare);
    CHECK(test, port.self == &spare);
    CHECK(test, port.take(port.self, &delivery));
    CHECK(test, port.take(port.self, NULL));
    CHECK(test, port.take(NULL, &delivery));
    CHECK_EQ_U64(test, port.idle_ms(port.self), 1000);
    CHECK_EQ_U64(test, port.idle_ms(NULL), 1000);
    CHECK(test, !port.busy(port.self));
    port.turn(port.self, &turn);
    port.turn(port.self, NULL);
    port.turn(NULL, &turn);
    CHECK(test, spare_is_blank());
}

static void the_driver_is_never_busy(ctest_t *test) {
    drv port;
    socket_kit_reset();
    CHECK(test, kit_start());
    port = socket_kit_port();
    CHECK(test, !port.busy(port.self));
    for (uint32_t index = 0; index < 4; index++) (void)kit_client_plan('S', 0);
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, kit_front.received, 4);
    CHECK(test, !port.busy(port.self));
}

static void no_connection_is_accepted_once_the_counter_is_spent(ctest_t *test) {
    net_conn *conn;
    socket_kit_reset();
    CHECK(test, kit_start());
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_sock.starts, 1);
    kit_sock.counter = UINT32_MAX;
    conn = kit_client_plan('A', 100);
    CHECK_EQ_U64(test, kit_turns(5), 5);
    CHECK(test, !conn->accepted);
    CHECK_EQ_U64(test, kit_front.received, 0);
}

static void a_fifth_client_waits_for_a_free_slot(ctest_t *test) {
    net_conn *conns[5];
    socket_kit_reset();
    CHECK(test, kit_start());
    for (uint32_t index = 0; index < 5; index++) conns[index] = kit_client_plan('S', 0);
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, !conns[4]->accepted);
    CHECK(test, kit_send_part(kit_conn_of(2), (kit_span){0, 100, 100}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, conns[1]->closed);
    CHECK(test, conns[4]->accepted);
    CHECK_EQ_U64(test, kit_sock.connections[1].conn, kit_conn_of(5));
    CHECK_EQ_U64(test, kit_front.received_of[5], 1);
}

CTEST_SUITE("socket_init",
            {"init_refuses_a_missing_or_wrong_part_and_leaves_the_driver_zero",
             init_refuses_a_missing_or_wrong_part_and_leaves_the_driver_zero},
            {"the_last_system_and_any_distinct_kinds_are_taken", the_last_system_and_any_distinct_kinds_are_taken},
            {"listen_reports_the_bound_port_once", listen_reports_the_bound_port_once},
            {"an_uninitialised_driver_takes_everything_and_does_nothing",
             an_uninitialised_driver_takes_everything_and_does_nothing},
            {"the_driver_is_never_busy", the_driver_is_never_busy},
            {"no_connection_is_accepted_once_the_counter_is_spent", no_connection_is_accepted_once_the_counter_is_spent},
            {"a_fifth_client_waits_for_a_free_slot", a_fifth_client_waits_for_a_free_slot})
