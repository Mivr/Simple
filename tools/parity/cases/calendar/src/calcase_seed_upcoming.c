
#include "tools/parity/cases/calendar/calcase_seed_facts.h"
#include "tools/parity/cases/calendar/calcase_seed_worlds.h"

enum { BASE = 1780000000, WINDOW = 7000, FILLERS = 60 };

static int64_t window(int64_t index) {
    return BASE + index * WINDOW;
}

static void brands(void) {
    char wide[41] = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
    seed_begin(0xE1, 0x5E);
    seed_brand(1, "Party Hall", "https://events.example/e/");
    seed_brand(2, "Quiet Room", "");
    seed_brand(3, "Wide Brand", wide);
    seed_brand(4, "Small House", "");
    seed_brand(6, "Caf\xC3\xA9 \"Two\"", "");
    seed_brand(7, "qqqqqqqqqqqqqqqqqqqqqqqqqqqq", "");
    seed_brand(8, "Caf\xC3\xA9", "");
}

static void fillers(void) {
    for (uint32_t index = 0; index < FILLERS; index++) {
        seed_event event = {index + 1, BASE + index, BASE + 5000, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
        seed_event_put(&event, "Filler night", "filler");
    }
    for (uint32_t index = 0; index < 3; index++) {
        seed_event event = {100 + index, BASE + 100 + index, BASE + 5000, 4, 0, SEED_STATUS_PUBLISHED, 1, 0};
        seed_event_put(&event, "Small night", NULL);
    }
}

static void put(uint32_t number, int64_t start, uint8_t brand, const char *name) {
    seed_event event = {number, start, start + 800, brand, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&event, name, NULL);
}

static void ordering(void) {
    int64_t base = window(1);
    put(0x201, base + 50, 2, "First");
    put(0x104, base + 100, 1, "A");
    put(0x105, base + 100, 1, "B");
    put(0x203, base + 100, 1, "C");
    put(0x202, base + 400, 2, "Last");
}

static void first_and_last(void) {
    seed_event later = {70, window(2) + 2000, window(2) + 3000, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event earlier = {71, window(2) + 1000, window(2) + 3000, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&later, "Later", NULL);
    seed_event_put(&earlier, "Earlier", NULL);
}

static void ending_now(void) {
    int64_t base = window(3);
    seed_event over = {80, base + 100, base + 499, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event ends = {81, base + 100, base + 500, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event ahead = {82, base + 600, base + 700, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&over, "Over", NULL);
    seed_event_put(&ends, "Ends now", NULL);
    seed_event_put(&ahead, "Ahead", NULL);
}

static void drafts_and_brands(void) {
    int64_t base = window(4);
    seed_event draft = {90, base + 100, base + 900, 1, 0, SEED_STATUS_DRAFT, 1, 0};
    seed_event shared = {94, window(5) + 100, window(5) + 900, 1, 2, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&draft, "Draft", NULL);
    put(91, base + 100, 1, "Public");
    put(92, window(5) + 200, 1, "Party only");
    put(93, window(5) + 300, 2, "Quiet one");
    seed_event_put(&shared, "Shared night", NULL);
}

static void every_field(void) {
    seed_event spring = {110, window(6) + 100, window(6) + 2000, 1, 0, SEED_STATUS_PUBLISHED, 2, 1};
    seed_event_put(&spring, "Spring social", "spring");
}

static void kinds_and_flags(void) {
    for (uint32_t kind = 0; kind < 4; kind++) {
        seed_event event = {120 + kind, window(7) + 100 + kind, window(7) + 900, 1, 0, SEED_STATUS_PUBLISHED, (uint8_t)kind, 0};
        seed_event_put(&event, "Kind check", NULL);
    }
    seed_event full = {130, window(8) + 100, window(8) + 900, 1, 0, SEED_STATUS_PUBLISHED, 1, 1};
    seed_event_put(&full, "Full", NULL);
    put(131, window(8) + 200, 1, "Open");
}

static void urls_and_brands(void) {
    char slug[57] = "ssssssssssssssssssssssssssssssssssssssssssssssssssssssss";
    int64_t base = window(9);
    seed_event wide = {143, base + 400, base + 900, 3, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event with_slug = {140, base + 100, base + 900, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event quiet = {142, base + 300, base + 900, 2, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&with_slug, "A", "slug-a");
    put(141, base + 200, 1, "B");
    seed_event_put(&quiet, "C", "slug-c");
    seed_event_put(&wide, "Wide", slug);
    put(144, base + 500, 5, "Orphan");
}

static void put_text_event(uint32_t number, int64_t start, const char *name, size_t length) {
    seed_event event = {number, start, start + 800, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_event_put(&event, NULL, NULL);
    seed_event_bytes(number, name, length);
}

static void texts(void) {
    static const char escaped[] = "Say \"hi\" \\ back\nline\ttab";
    static const char accents[] = "Caf\xC3\xA9 \xD0\x9D\xD0\xBE\xD1\x89 \xE2\x82\xAC \xF0\x9F\x8E\xB5";
    static const char with_nul[] = {'A', 'B', '\0', 'C', 'D'};
    char whole[57] = "nnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn";
    int64_t base = window(10);
    seed_event full = {152, base + 300, base + 900, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    put_text_event(150, base + 100, escaped, sizeof escaped - 1u);
    put_text_event(151, base + 200, accents, sizeof accents - 1u);
    seed_event_put(&full, whole, "slug");
    put_text_event(153, base + 400, with_nul, sizeof with_nul);
    put_text_event(154, base + 500, "", 0);
}

static void brand_events(void) {
    int64_t base = window(11);
    put(155, base + 100, 6, "x");
    put(156, base + 200, 7, "x");
    put(157, base + 300, 8, "x");
}

void seed_world_upcoming(void) {
    brands();
    fillers();
    ordering();
    first_and_last();
    ending_now();
    drafts_and_brands();
    every_field();
    kinds_and_flags();
    urls_and_brands();
    texts();
    brand_events();
}
