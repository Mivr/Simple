#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { PROBE_BYTES = 384, PAYLOAD_ROOM = 80, TEXT_MOST = 256 };

static const char g_piece[] = "-not-real-";
static const char g_run[] = "FakeTok3n-not";
static const char g_probed_body[] = "{\"field\":\"-not-real-\",\"tok\":\"FakeTok3n-not-real-0000-abcdefghijklmnop\"}";
static const char g_shared_body[] =
    "{\"field\":\"bad token FakeTok3n-not-real-0000-abcdef\",\"tok\":\"FakeTok3n-not-real-0000-abcdefghijklmnop\"}";

static credfx_template g_rules;
static cred_captured g_captured;

const char *__asan_default_options(void);

const char *__asan_default_options(void) {
    return "detect_stack_use_after_return=0";
}

static void add_plain(uint8_t kind, uint32_t most, const char *name) {
    unsigned char payload[PAYLOAD_ROOM];
    size_t length = strlen(name);
    payload[0] = (unsigned char)(most & 0xFF);
    payload[1] = (unsigned char)(most >> 8 & 0xFF);
    payload[2] = (unsigned char)(most >> 16 & 0xFF);
    payload[3] = (unsigned char)(most >> 24);
    memcpy(payload + 4, name, length);
    credfx_raw(&g_rules, kind, (core_str_t){(const char *)payload, 4 + length});
}

static cred_rc capture_body(const char *body) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "field");
    return cred_capture(credfx_str(&g_rules), credfx_view(body), &g_captured);
}

static bool refused(void) {
    return g_captured.plain_count == 1 && g_captured.plain_state[0] == CRED_PLAIN_REFUSED &&
           g_captured.plain_text[0].ptr == NULL && g_captured.plain_text[0].len == 0 && g_captured.plain_number[0] == 0;
}

static bool area_holds(const volatile unsigned char *area, const char *needle) {
    size_t length = strlen(needle);
    for (size_t index = 0; index + length <= PROBE_BYTES; index++) {
        size_t matched = 0;
        while (matched < length && area[index + matched] == (unsigned char)needle[matched]) {
            matched++;
        }
        if (matched == length) {
            return true;
        }
    }
    return false;
}

static void area_fill(volatile unsigned char *area, unsigned char value) {
    for (size_t index = 0; index < PROBE_BYTES; index++) {
        area[index] = value;
    }
}

static bool use_area(volatile unsigned char *area, const char *needle) {
    if (needle[0] == '\0') {
        area_fill(area, 0);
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
    area_fill(area, 0);
    for (size_t index = 0; index < length; index++) {
        area[PROBE_BYTES / 2 + index] = (unsigned char)needle[index];
    }
}

static void (*volatile g_plant)(const char *needle) = plant_bytes;

static void scrub(void) {
    (void)g_probe("");
}

static void t_the_probe_finds_bytes_a_function_leaves_behind(ctest_t *test) {
    scrub();
    CHECK(test, !g_probe(g_piece));
    g_plant(g_piece);
    CHECK(test, g_probe(g_piece));
    scrub();
    CHECK(test, !g_probe(g_piece));
    g_plant(g_run);
    CHECK(test, g_probe(g_run));
    scrub();
    CHECK(test, !g_probe(g_run));
}

static void t_a_refusal_leaves_no_byte_of_the_piece_behind(ctest_t *test) {
    bool on_stack;
    scrub();
    CHECK(test, capture_body(g_probed_body) == CRED_OK);
    on_stack = g_probe(g_piece);
    CHECK(test, refused() && g_captured.count == 1);
    CHECK(test, !on_stack);
    CHECK(test, !credfx_holds((const char *)&g_captured, sizeof g_captured, "-not-real-"));
    CHECK(test, !credfx_holds((const char *)&g_captured, sizeof g_captured, "-not-rea"));
}

static void t_a_shared_run_refusal_leaves_no_copy_on_the_stack(ctest_t *test) {
    bool on_stack;
    scrub();
    CHECK(test, capture_body(g_shared_body) == CRED_OK);
    on_stack = g_probe(g_run);
    CHECK(test, refused() && g_captured.count == 1);
    CHECK(test, !on_stack);
    CHECK(test, !credfx_holds((const char *)&g_captured, sizeof g_captured, "FakeTok3"));
}

CTEST_SUITE("cred_wipe",
            {"the_probe_finds_bytes_a_function_leaves_behind", t_the_probe_finds_bytes_a_function_leaves_behind},
            {"a_refusal_leaves_no_byte_of_the_piece_behind", t_a_refusal_leaves_no_byte_of_the_piece_behind},
            {"a_shared_run_refusal_leaves_no_copy_on_the_stack", t_a_shared_run_refusal_leaves_no_copy_on_the_stack})
