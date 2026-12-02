#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credpair.h"

enum { PAIRS = 6000, INPUT_MAX = 420, INPUT_MIN = CREDPAIR_HEADER };

static uint8_t g_input[INPUT_MAX];
static credpair g_pair;
static uint32_t g_state;

static uint8_t next_byte(void) {
    g_state = g_state * 1103515245u + 12345u;
    return (uint8_t)(g_state >> 16);
}

static void build_pair(size_t number) {
    size_t size = INPUT_MIN + (size_t)next_byte() * (INPUT_MAX - INPUT_MIN) / 255u;
    for (size_t index = 0; index < size; index++) {
        g_input[index] = next_byte();
    }
    g_input[0] = (uint8_t)((g_input[0] & 0xF0) | (number & 0x0F));
    credpair_build(&g_pair, g_input, size);
}

static bool symmetric(void) {
    core_str_t text = credpair_text(&g_pair);
    core_str_t secret = credpair_secret(&g_pair);
    return cred_text_shares(text, secret) == cred_text_shares(secret, text);
}

static void t_agrees_with_cred_capture(ctest_t *test) {
    size_t refused = 0;
    size_t disagreements = 0;
    g_state = 7u;
    for (size_t number = 0; number < PAIRS; number++) {
        build_pair(number);
        disagreements += credpair_capture_agrees(&g_pair) ? 0u : 1u;
        refused += cred_text_shares(credpair_text(&g_pair), credpair_secret(&g_pair)) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, disagreements, 0);
    CHECK(test, refused > PAIRS / 10 && refused < PAIRS - PAIRS / 10);
}

static void t_agrees_with_a_plain_quadratic_search(ctest_t *test) {
    size_t disagreements = 0;
    size_t escaped = 0;
    g_state = 11u;
    for (size_t number = 0; number < PAIRS; number++) {
        bool got;
        build_pair(number);
        got = cred_text_shares(credpair_text(&g_pair), credpair_secret(&g_pair));
        disagreements += got == credpair_model_shares(credpair_text(&g_pair), credpair_secret(&g_pair)) ? 0u : 1u;
        escaped += g_pair.escaped ? 1u : 0u;
    }
    CHECK_EQ_U64(test, disagreements, 0);
    CHECK(test, escaped > PAIRS / 4);
}

static void t_the_answer_is_symmetric_without_escapes(ctest_t *test) {
    size_t compared = 0;
    size_t asymmetric = 0;
    g_state = 13u;
    for (size_t number = 0; number < PAIRS; number++) {
        build_pair(number);
        if (g_pair.escaped || g_pair.secret_len > CRED_PLAIN_TEXT_MAX) {
            continue;
        }
        compared++;
        asymmetric += symmetric() ? 0u : 1u;
    }
    CHECK_EQ_U64(test, asymmetric, 0);
    CHECK(test, compared > PAIRS / 4);
}

CTEST_SUITE("cred_shares_pair", {"agrees_with_cred_capture", t_agrees_with_cred_capture},
            {"agrees_with_a_plain_quadratic_search", t_agrees_with_a_plain_quadratic_search},
            {"the_answer_is_symmetric_without_escapes", t_the_answer_is_symmetric_without_escapes})
