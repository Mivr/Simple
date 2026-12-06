/* Tests for pct.h (T538c): the stack probe. After url_pct_encode has returned, a chain of functions called at the same depth, each
 * with a 448-byte volatile local array (below the 512-byte frame limit), reads the stack the call used. The last "%XX" triple that
 * the encoder built must not be there. Before each call the same stack is scrubbed with zeros, and a control shows that the probe
 * does find bytes that a function leaves behind. Under the sanitizer build the fake stack of AddressSanitizer is switched off for this binary, so that frames are on the real stack.
 * Public header only. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pct/pct.h"

enum { PROBE_BYTES = 384, TRIPLE = 3, STORE_BYTES = 64 };

static char STORE[STORE_BYTES];
static uint8_t NEEDLE[TRIPLE];

const char *__asan_default_options(void);

const char *__asan_default_options(void) {
    return "detect_stack_use_after_return=0";
}

static bool area_holds(const volatile uint8_t *area, const uint8_t *needle, size_t length) {
    for (size_t index = 0; index + length <= PROBE_BYTES; index++) {
        size_t matched = 0;
        while (matched < length && area[index + matched] == needle[matched]) {
            matched++;
        }
        if (matched == length) {
            return true;
        }
    }
    return false;
}

static void area_fill(volatile uint8_t *area, uint8_t value) {
    for (size_t index = 0; index < PROBE_BYTES; index++) {
        area[index] = value;
    }
}

static bool use_area(volatile uint8_t *area, const uint8_t *needle, size_t length) {
    if (length == 0) {
        area_fill(area, 0);
        return false;
    }
    return area_holds(area, needle, length);
}

static bool probe_fourth(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    return use_area(area, needle, length);
}

static bool (*volatile g_probe_fourth)(const uint8_t *needle, size_t length) = probe_fourth;

static bool probe_third(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    bool deeper = g_probe_fourth(needle, length);
    return use_area(area, needle, length) || deeper;
}

static bool (*volatile g_probe_third)(const uint8_t *needle, size_t length) = probe_third;

static bool probe_second(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    bool deeper = g_probe_third(needle, length);
    return use_area(area, needle, length) || deeper;
}

static bool (*volatile g_probe_second)(const uint8_t *needle, size_t length) = probe_second;

static bool probe_first(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    bool deeper = g_probe_second(needle, length);
    return use_area(area, needle, length) || deeper;
}

static bool (*volatile g_probe)(const uint8_t *needle, size_t length) = probe_first;

static void plant_bytes(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    area_fill(area, 0);
    for (size_t index = 0; index < length; index++) {
        area[PROBE_BYTES / 2 + index] = needle[index];
    }
}

static void (*volatile g_plant)(const uint8_t *needle, size_t length) = plant_bytes;

static void scrub(void) {
    (void)g_probe(NEEDLE, 0);
}

static bool encode_leaves(core_str_t input, size_t capacity, const char *triple, url_status_t want) {
    core_buf_t buf;
    scrub();
    if (!core_buf_init(&buf, STORE, capacity) || url_pct_encode(&buf, input) != want) {
        return true;
    }
    memcpy(NEEDLE, triple, TRIPLE);
    return g_probe(NEEDLE, TRIPLE);
}

static void t_the_probe_finds_bytes_a_function_leaves_behind(ctest_t *t) {
    memcpy(NEEDLE, "%BE", TRIPLE);
    scrub();
    CHECK(t, !g_probe(NEEDLE, TRIPLE));
    g_plant(NEEDLE, TRIPLE);
    CHECK(t, g_probe(NEEDLE, TRIPLE));
    scrub();
    CHECK(t, !g_probe(NEEDLE, TRIPLE));
}

static void t_url_pct_encode_leaves_no_triple_after_a_complete_encoding(ctest_t *t) {
    CHECK(t, !encode_leaves((core_str_t){"ab\xc9\xbe", 4}, STORE_BYTES, "%BE", URL_OK));
    CHECK(t, !encode_leaves((core_str_t){"\xd7-x\xa1~", 5}, STORE_BYTES, "%A1", URL_OK));
    CHECK(t, !encode_leaves((core_str_t){"\xc3\xa9\xe2\x82\xac", 5}, STORE_BYTES, "%AC", URL_OK));
}

static void t_url_pct_encode_leaves_no_triple_after_an_overflow(ctest_t *t) {
    CHECK(t, !encode_leaves((core_str_t){"ab\xc9\xbe", 4}, 5, "%BE", URL_E_OVERFLOW));
    CHECK(t, !encode_leaves((core_str_t){"\xc3\xa9\xe2\x82\xac", 5}, 8, "%AC", URL_E_OVERFLOW));
}

CTEST_SUITE("url_pct_wipe",
    {"the_probe_finds_bytes_a_function_leaves_behind", t_the_probe_finds_bytes_a_function_leaves_behind},
    {"url_pct_encode_leaves_no_triple_after_a_complete_encoding", t_url_pct_encode_leaves_no_triple_after_a_complete_encoding},
    {"url_pct_encode_leaves_no_triple_after_an_overflow", t_url_pct_encode_leaves_no_triple_after_an_overflow})
