#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { PROBE_BYTES = 384, OFFSET_RUN = 16 };

static const char g_guarded_text[] = {'b', 'a', 'd', ' ', 'F', 'a', 'k', 'e', 'T', 'o', 'k', '3', 'n', '-', 'n', 'o', 't'};
static const char g_guarded_secret[] = {'F', 'a', 'k', 'e', 'T', 'o', 'k', '3', 'n', '-', 'n', 'o', 't', '-', 'r', 'e', 'a', 'l'};
static const char g_guarded_miss[] = {'b', 'a', 'd', ' ', 'F', 'a', 'k', 'e', 'T', 'o', 'k'};
static const char g_around[] = "<FakeTok3n-not-real>";
static const char g_hit_text[] = "a long text: FakeTok3n-not-real-0000";
static const char g_hit_secret[] = "FakeTok3n-not-real-0000-abcdefghijklmnop";
static const char g_run[] = "FakeTok3n-not";
static const unsigned char g_offsets[OFFSET_RUN] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

typedef struct probe_needle {
    const unsigned char *bytes;
    size_t length;
} probe_needle;

const char *__asan_default_options(void);

const char *__asan_default_options(void) {
    return "detect_stack_use_after_return=0";
}

static bool area_holds(const volatile unsigned char *area, probe_needle needle) {
    for (size_t index = 0; index + needle.length <= PROBE_BYTES; index++) {
        size_t matched = 0;
        while (matched < needle.length && area[index + matched] == needle.bytes[matched]) {
            matched++;
        }
        if (matched == needle.length) {
            return true;
        }
    }
    return false;
}

static bool use_area(volatile unsigned char *area, probe_needle needle) {
    if (needle.length == 0) {
        for (size_t index = 0; index < PROBE_BYTES; index++) {
            area[index] = 0;
        }
        return false;
    }
    return area_holds(area, needle);
}

static bool probe_seventh(probe_needle needle) {
    volatile unsigned char area[PROBE_BYTES];
    return use_area(area, needle);
}

static bool (*volatile g_probe_seventh)(probe_needle needle) = probe_seventh;

static bool probe_sixth(probe_needle needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_seventh(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_sixth)(probe_needle needle) = probe_sixth;

static bool probe_fifth(probe_needle needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_sixth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_fifth)(probe_needle needle) = probe_fifth;

static bool probe_fourth(probe_needle needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_fifth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_fourth)(probe_needle needle) = probe_fourth;

static bool probe_third(probe_needle needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_fourth(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_third)(probe_needle needle) = probe_third;

static bool probe_second(probe_needle needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_third(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe_second)(probe_needle needle) = probe_second;

static bool probe_first(probe_needle needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_second(needle);
    return use_area(area, needle) || deeper;
}

static bool (*volatile g_probe)(probe_needle needle) = probe_first;

static void plant_bytes(probe_needle needle) {
    volatile unsigned char area[PROBE_BYTES];
    for (size_t index = 0; index < PROBE_BYTES; index++) {
        area[index] = 0;
    }
    for (size_t index = 0; index < needle.length; index++) {
        area[PROBE_BYTES / 2 + index] = needle.bytes[index];
    }
}

static void (*volatile g_plant)(probe_needle needle) = plant_bytes;

static probe_needle text_needle(const char *text) {
    return (probe_needle){(const unsigned char *)text, strlen(text)};
}

static probe_needle offsets_needle(void) {
    return (probe_needle){g_offsets, OFFSET_RUN};
}

static void scrub(void) {
    (void)g_probe((probe_needle){NULL, 0});
}

static bool (*volatile g_shares)(core_str_t text, core_str_t secret) = cred_text_shares;

static void t_reads_only_its_views_and_writes_nothing(ctest_t *test) {
    core_str_t text = {g_guarded_text, sizeof g_guarded_text};
    core_str_t secret = {g_guarded_secret, sizeof g_guarded_secret};
    core_str_t miss = {g_guarded_miss, sizeof g_guarded_miss};
    CHECK(test, cred_text_shares(text, secret));
    CHECK(test, cred_text_shares(secret, text));
    CHECK(test, !cred_text_shares(miss, secret));
    CHECK(test, !cred_text_shares((core_str_t){g_around + 1, 7}, credfx_view(g_hit_secret)));
    CHECK(test, !cred_text_shares((core_str_t){g_around + 2, 7}, credfx_view(g_hit_secret)));
    CHECK(test, cred_text_shares((core_str_t){g_around + 1, 8}, credfx_view(g_hit_secret)));
    CHECK(test, !cred_text_shares(credfx_view("FakeTok3n"), (core_str_t){g_around, 8}));
    CHECK(test, !cred_text_shares(credfx_view("xFakeTok3"), (core_str_t){g_around + 2, 8}));
    CHECK(test, cred_text_shares(credfx_view("FakeTok3n"), (core_str_t){g_around, 9}));
}

static void t_the_probe_finds_bytes_a_function_leaves_behind(ctest_t *test) {
    scrub();
    CHECK(test, !g_probe(text_needle(g_run)));
    g_plant(text_needle(g_run));
    CHECK(test, g_probe(text_needle(g_run)));
    scrub();
    CHECK(test, !g_probe(offsets_needle()));
    g_plant(offsets_needle());
    CHECK(test, g_probe(offsets_needle()));
    scrub();
    CHECK(test, !g_probe(offsets_needle()));
}

static void t_a_hit_leaves_no_copy_on_the_stack(ctest_t *test) {
    bool hit;
    bool run_on_stack;
    bool offsets_on_stack;
    scrub();
    hit = g_shares(credfx_view(g_hit_text), credfx_view(g_hit_secret));
    run_on_stack = g_probe(text_needle(g_run));
    scrub();
    hit = g_shares(credfx_view(g_hit_text), credfx_view(g_hit_secret)) && hit;
    offsets_on_stack = g_probe(offsets_needle());
    CHECK(test, hit);
    CHECK(test, !run_on_stack);
    CHECK(test, !offsets_on_stack);
}

static void t_a_miss_leaves_no_copy_on_the_stack(ctest_t *test) {
    bool hit;
    bool offsets_on_stack;
    scrub();
    hit = g_shares(credfx_view("a long text: FakeTok and more"), credfx_view(g_hit_secret));
    offsets_on_stack = g_probe(offsets_needle());
    CHECK(test, !hit);
    CHECK(test, !offsets_on_stack);
}

CTEST_SUITE("cred_shares_wipe", {"reads_only_its_views_and_writes_nothing", t_reads_only_its_views_and_writes_nothing},
            {"the_probe_finds_bytes_a_function_leaves_behind", t_the_probe_finds_bytes_a_function_leaves_behind},
            {"a_hit_leaves_no_copy_on_the_stack", t_a_hit_leaves_no_copy_on_the_stack},
            {"a_miss_leaves_no_copy_on_the_stack", t_a_miss_leaves_no_copy_on_the_stack})
