#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static const char k_host[] = TLS_PEER_HOST;
static const char k_ok[] = "HTTP/1.1 204 No Content\r\n\r\n";
static char g_spelled[HTTPSX_HOSTS + 1][sizeof TLS_PEER_HOST];

static bool ready(const uint8_t *addrs, size_t n)
{
    httpsx_kit_reset();
    kit_dns(core_str_from_cstr(k_host), addrs, n);
    kit_answer_cstr(k_ok, KIT_END_HANG);
    return kit_init(kit_x());
}

static httpsx_rc_t get_to(const char *host)
{
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(host, "/");
    return kit_exchange(&rq, 0u, &rs);
}

static httpsx_rc_t get(void)
{
    return get_to(k_host);
}

static void t_second_exchange_needs_no_lookup(ctest_t *t)
{
    static const uint8_t addrs[] = {1u};
    CHECK(t, ready(addrs, 1u));
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), 1);
    CHECK_EQ_U64(t, kit_attempts(), 3);
}

static void t_the_address_that_answered_is_remembered(ctest_t *t)
{
    static const uint8_t addrs[] = {2u, 3u};
    CHECK(t, ready(addrs, 2u));
    kit_addr(2u, KIT_REFUSE, KIT_ID_VALID);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), 1);
    CHECK_EQ_U64(t, kit_attempts(), 3);
    CHECK_EQ_U64(t, kit_attempt(0), 2);
    CHECK_EQ_U64(t, kit_attempt(1), 3);
    CHECK_EQ_U64(t, kit_attempt(2), 3);
}

static void t_an_address_connected_at_once_is_remembered(ctest_t *t)
{
    static const uint8_t addrs[] = {4u};
    CHECK(t, ready(addrs, 1u));
    kit_addr(4u, KIT_ACCEPT_AT_ONCE, KIT_ID_VALID);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), 1);
    CHECK_EQ_U64(t, kit_attempt(1), 4);
}

static void t_refused_remembered_address_takes_one_lookup(ctest_t *t)
{
    static const uint8_t first[] = {5u};
    static const uint8_t later[] = {6u};
    CHECK(t, ready(first, 1u));
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    kit_addr(5u, KIT_REFUSE, KIT_ID_VALID);
    kit_dns(core_str_from_cstr(k_host), later, 1u);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), 2);
    CHECK_EQ_U64(t, kit_attempt(1), 5);
    CHECK_EQ_U64(t, kit_attempt(2), 6);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), 2);
    CHECK_EQ_U64(t, kit_attempt(3), 6);
}

static void t_stale_address_with_another_certificate_takes_one_lookup(ctest_t *t)
{
    static const uint8_t addrs[] = {7u};
    static const uint8_t later[] = {12u};
    CHECK(t, ready(addrs, 1u));
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    kit_addr(7u, KIT_ACCEPT, KIT_ID_WRONG_HOST);
    kit_dns(core_str_from_cstr(k_host), later, 1u);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), 2);
    CHECK_EQ_U64(t, kit_attempts(), 3);
    CHECK_EQ_U64(t, kit_attempt(1), 7);
    CHECK_EQ_U64(t, kit_attempt(2), 12);
}

static void t_timeout_on_remembered_address_forgets_it(ctest_t *t)
{
    static const uint8_t addrs[] = {8u};
    CHECK(t, ready(addrs, 1u));
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    kit_addr(8u, KIT_STALL, KIT_ID_VALID);
    CHECK_EQ_U64(t, get(), HTTPSX_E_TIMEOUT);
    CHECK_EQ_U64(t, kit_lookups(), 1);
    kit_addr(8u, KIT_ACCEPT, KIT_ID_VALID);
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), 2);
}

static void t_write_timeout_on_remembered_address_takes_no_lookup(ctest_t *t)
{
    static const uint8_t addrs[] = {13u};
    CHECK(t, ready(addrs, 1u));
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    kit_stall_every_write();
    CHECK_EQ_U64(t, get(), HTTPSX_E_TIMEOUT);
    CHECK_EQ_U64(t, kit_lookups(), 1);
    CHECK_EQ_U64(t, kit_attempts(), 2);
}

static void t_failed_handshake_remembers_nothing(ctest_t *t)
{
    static const uint8_t addrs[] = {9u};
    CHECK(t, ready(addrs, 1u));
    kit_addr(9u, KIT_ACCEPT, KIT_ID_UNKNOWN_CA);
    CHECK_EQ_U64(t, get(), HTTPSX_E_TLS);
    CHECK_EQ_U64(t, get(), HTTPSX_E_TLS);
    CHECK_EQ_U64(t, kit_lookups(), 2);
    CHECK_EQ_U64(t, kit_attempts(), 2);
}

static void t_failed_answer_keeps_the_address(ctest_t *t)
{
    static const uint8_t addrs[] = {10u};
    CHECK(t, ready(addrs, 1u));
    kit_answer_cstr("nonsense\r\n\r\n", KIT_END_HANG);
    CHECK_EQ_U64(t, get(), HTTPSX_E_BAD_ANSWER);
    CHECK_EQ_U64(t, get(), HTTPSX_E_BAD_ANSWER);
    CHECK_EQ_U64(t, kit_lookups(), 1);
}

static void t_lookup_after_a_failed_memory_can_fail_too(ctest_t *t)
{
    static const uint8_t addrs[] = {11u};
    CHECK(t, ready(addrs, 1u));
    CHECK_EQ_U64(t, get(), HTTPSX_OK);
    kit_addr(11u, KIT_REFUSE, KIT_ID_VALID);
    CHECK_EQ_U64(t, get(), HTTPSX_E_UNREACHABLE);
    CHECK_EQ_U64(t, kit_lookups(), 2);
    CHECK_EQ_U64(t, kit_attempts(), 3);
    CHECK_EQ_U64(t, kit_open_fds(), 0);
}

static void spell(size_t i)
{
    static const size_t letters[] = {0u, 1u, 2u, 4u};
    size_t k;
    memcpy(g_spelled[i], TLS_PEER_HOST, sizeof TLS_PEER_HOST);
    for (k = 0; k < 4u; k++) {
        if ((i >> k) & 1u) {
            g_spelled[i][letters[k]] = (char) (g_spelled[i][letters[k]] - 'a' + 'A');
        }
    }
    kit_dns_cstr(g_spelled[i], (uint8_t) (1u + i % 4u));
}

static void fill_every_slot(ctest_t *t)
{
    size_t i;
    for (i = 0; i <= HTTPSX_HOSTS; i++) {
        spell(i);
    }
    for (i = 0; i < HTTPSX_HOSTS; i++) {
        CHECK_EQ_U64(t, get_to(g_spelled[i]), HTTPSX_OK);
    }
}

static void t_hosts_are_remembered_each_by_its_own_spelling(ctest_t *t)
{
    size_t i;
    httpsx_kit_reset();
    kit_answer_cstr(k_ok, KIT_END_HANG);
    CHECK(t, kit_init(kit_x()));
    fill_every_slot(t);
    for (i = 0; i < HTTPSX_HOSTS; i++) {
        CHECK_EQ_U64(t, get_to(g_spelled[i]), HTTPSX_OK);
    }
    CHECK_EQ_U64(t, kit_lookups(), HTTPSX_HOSTS);
}

static void t_least_recently_used_host_makes_room(ctest_t *t)
{
    httpsx_kit_reset();
    kit_answer_cstr(k_ok, KIT_END_HANG);
    CHECK(t, kit_init(kit_x()));
    fill_every_slot(t);
    CHECK_EQ_U64(t, get_to(g_spelled[0]), HTTPSX_OK);
    CHECK_EQ_U64(t, get_to(g_spelled[HTTPSX_HOSTS]), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), HTTPSX_HOSTS + 1u);
    CHECK_EQ_U64(t, get_to(g_spelled[0]), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), HTTPSX_HOSTS + 1u);
    CHECK_EQ_U64(t, get_to(g_spelled[1]), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), HTTPSX_HOSTS + 2u);
}

CTEST_SUITE("httpsx_memo",
    {"second_exchange_needs_no_lookup", t_second_exchange_needs_no_lookup},
    {"the_address_that_answered_is_remembered", t_the_address_that_answered_is_remembered},
    {"an_address_connected_at_once_is_remembered", t_an_address_connected_at_once_is_remembered},
    {"refused_remembered_address_takes_one_lookup", t_refused_remembered_address_takes_one_lookup},
    {"stale_address_with_another_certificate_takes_one_lookup",
     t_stale_address_with_another_certificate_takes_one_lookup},
    {"timeout_on_remembered_address_forgets_it", t_timeout_on_remembered_address_forgets_it},
    {"write_timeout_on_remembered_address_takes_no_lookup", t_write_timeout_on_remembered_address_takes_no_lookup},
    {"failed_handshake_remembers_nothing", t_failed_handshake_remembers_nothing},
    {"failed_answer_keeps_the_address", t_failed_answer_keeps_the_address},
    {"lookup_after_a_failed_memory_can_fail_too", t_lookup_after_a_failed_memory_can_fail_too},
    {"hosts_are_remembered_each_by_its_own_spelling", t_hosts_are_remembered_each_by_its_own_spelling},
    {"least_recently_used_host_makes_room", t_least_recently_used_host_makes_room})
