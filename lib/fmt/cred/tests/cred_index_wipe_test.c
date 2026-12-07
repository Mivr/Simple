#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credidx.h"

enum { PROBE_BYTES = 384, WINDOW_BYTES = CRED_ECHO_MIN };

static const char g_secret[] = "xyz-not-real-tok3n-0000-qrstuvw";
static const char g_hit_text[] = "{\"m\":\"bad token xyz-not-real-tok3n\"}";
static const char g_escaped_hit[] = "{\"m\":\"bad token xyz\\u002dnot\\u002dreal\"}";
static const char g_miss_text[] = "{\"m\":\"nothing here but xyz-not and l-tok3n\"}";

static cred_index g_index;

const char *__asan_default_options(void);

const char *__asan_default_options(void) {
    return "detect_stack_use_after_return=0";
}

static bool window_at(const volatile unsigned char *area, size_t index, const char *needle, size_t from) {
    for (size_t offset = 0; offset < WINDOW_BYTES; offset++) {
        if (area[index + offset] != (unsigned char)needle[from + offset]) {
            return false;
        }
    }
    return true;
}

static bool area_holds(const volatile unsigned char *area, const char *needle) {
    size_t length = strlen(needle);
    for (size_t index = 0; index + WINDOW_BYTES <= PROBE_BYTES; index++) {
        for (size_t from = 0; from + WINDOW_BYTES <= length; from++) {
            if (window_at(area, index, needle, from)) {
                return true;
            }
        }
    }
    return false;
}

static bool use_area(volatile unsigned char *area, const char *needle) {
    if (needle[0] == '\0') {
        for (size_t index = 0; index < PROBE_BYTES; index++) {
            area[index] = 0;
        }
        return false;
    }
    return area_holds(area, needle);
}

static bool probe_fourteenth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    return use_area(area, needle);
}

static bool (*volatile g_probe_fourteenth)(const char *needle) = probe_fourteenth;

static bool probe_thirteenth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_fourteenth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_thirteenth)(const char *needle) = probe_thirteenth;

static bool probe_twelfth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_thirteenth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_twelfth)(const char *needle) = probe_twelfth;

static bool probe_eleventh(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_twelfth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_eleventh)(const char *needle) = probe_eleventh;

static bool probe_tenth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_eleventh(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_tenth)(const char *needle) = probe_tenth;

static bool probe_ninth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_tenth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_ninth)(const char *needle) = probe_ninth;

static bool probe_eighth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_ninth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_eighth)(const char *needle) = probe_eighth;

static bool probe_seventh(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_eighth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_seventh)(const char *needle) = probe_seventh;

static bool probe_sixth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_seventh(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_sixth)(const char *needle) = probe_sixth;

static bool probe_fifth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_sixth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_fifth)(const char *needle) = probe_fifth;

static bool probe_fourth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_fifth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_fourth)(const char *needle) = probe_fourth;

static bool probe_third(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_fourth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_third)(const char *needle) = probe_third;

static bool probe_second(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_third(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_second)(const char *needle) = probe_second;

static bool probe_first(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_second(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe)(const char *needle) = probe_first;

static void plant_bytes(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    size_t length = strlen(needle);
    for (size_t index = 0; index < PROBE_BYTES; index++) {
        area[index] = 0;
    }
    for (size_t index = 0; index < length && index < PROBE_BYTES / 2; index++) {
        area[PROBE_BYTES / 2 + index] = (unsigned char)needle[index];
    }
}

static void (*volatile g_plant)(const char *needle) = plant_bytes;

static void plant_key(const char *needle) {
    volatile uint64_t keys[PROBE_BYTES / 8];
    uint64_t key = 0;
    for (size_t index = 0; index < WINDOW_BYTES; index++) {
        key |= (uint64_t)(unsigned char)needle[index] << (8 * index);
    }
    for (size_t index = 0; index < PROBE_BYTES / 8; index++) {
        keys[index] = index == PROBE_BYTES / 16 ? key : 0;
    }
}

static void (*volatile g_plant_key)(const char *needle) = plant_key;

static void scrub(void) {
    (void)g_probe("");
}

static void build(void) {
    memset(&g_index, 0, sizeof g_index);
    cred_index_add(&g_index, credidx_view(g_secret));
    cred_index_seal(&g_index);
}

static void t_the_probe_finds_bytes_a_function_leaves_behind(ctest_t *test) {
    scrub();
    CHECK(test, !g_probe(g_secret));
    g_plant("not-real-t");
    CHECK(test, g_probe(g_secret));
    scrub();
    CHECK(test, !g_probe(g_secret));
    g_plant_key(g_secret + 9);
    CHECK(test, g_probe(g_secret));
    scrub();
    CHECK(test, !g_probe(g_secret));
}

static void t_the_build_leaves_no_copy_on_the_stack(ctest_t *test) {
    bool on_stack;
    scrub();
    build();
    on_stack = g_probe(g_secret);
    CHECK(test, g_index.state == CRED_INDEX_SEALED && g_index.mixed > 0);
    CHECK(test, !on_stack);
}

static void t_a_search_with_a_hit_leaves_no_copy_on_the_stack(ctest_t *test) {
    bool found;
    bool on_stack;
    build();
    scrub();
    found = credidx_finds(&g_index, g_hit_text);
    on_stack = g_probe(g_secret);
    CHECK(test, found);
    CHECK(test, !on_stack);
    scrub();
    found = credidx_finds(&g_index, g_escaped_hit);
    on_stack = g_probe(g_secret);
    CHECK(test, found);
    CHECK(test, !on_stack);
}

static void t_a_search_with_a_miss_leaves_no_copy_on_the_stack(ctest_t *test) {
    bool found;
    bool on_stack;
    build();
    scrub();
    found = credidx_finds(&g_index, g_miss_text);
    on_stack = g_probe(g_secret);
    CHECK(test, !found);
    CHECK(test, !on_stack);
}

static void t_the_wipe_leaves_no_window_in_the_index(ctest_t *test) {
    build();
    CHECK(test, credidx_holds(&g_index, sizeof g_index, credidx_view("not-real")));
    cred_index_wipe(&g_index);
    CHECK(test, credidx_all_zero(&g_index, sizeof g_index));
}

CTEST_SUITE("cred_index_wipe",
            {"the_probe_finds_bytes_a_function_leaves_behind", t_the_probe_finds_bytes_a_function_leaves_behind},
            {"the_build_leaves_no_copy_on_the_stack", t_the_build_leaves_no_copy_on_the_stack},
            {"a_search_with_a_hit_leaves_no_copy_on_the_stack", t_a_search_with_a_hit_leaves_no_copy_on_the_stack},
            {"a_search_with_a_miss_leaves_no_copy_on_the_stack", t_a_search_with_a_miss_leaves_no_copy_on_the_stack},
            {"the_wipe_leaves_no_window_in_the_index", t_the_wipe_leaves_no_window_in_the_index})
