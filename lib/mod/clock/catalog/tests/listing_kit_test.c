#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { TEXT_BYTES = 512, FIXTURE_SCOPE = 1 };

static const ev_catalog *const fixture_libraries[] = {&clock_library};
static const ev_entry *const kept_entries[] = {&clock_tick_entry, &clock_wake_entry};
static const ev_entry *const swapped_entries[] = {&clock_wake_entry, &clock_tick_entry};
static const ev_catalog kept = {.name = "fixture.kept", .scope = FIXTURE_SCOPE, .entries = kept_entries,
                                .entry_count = 2, .libraries = fixture_libraries, .library_count = 1};
static const ev_catalog swapped = {.name = "fixture.swapped", .scope = FIXTURE_SCOPE, .entries = swapped_entries,
                                   .entry_count = 2, .libraries = fixture_libraries, .library_count = 1};

static char text[TEXT_BYTES];

static listing_text with_wake_line(const char *digest) {
    int length = snprintf(text, sizeof text, "lock 1 fixture.kept 1\n0 clock.tick %064d\n1 clock.wake %s\nhead 2 0\n", 0,
                          digest);
    return (listing_text){(const unsigned char *)text, length > 0 ? (size_t)length : 0};
}

static const char *wake_digest(void) {
    static char digest[2 * EVCAT_HASH_BYTES + 1];
    uint8_t hash[EVCAT_HASH_BYTES];
    if (!evcat_entry_hash(&clock_wake_entry, hash)) return "";
    for (size_t index = 0; index < EVCAT_HASH_BYTES; index++) (void)snprintf(digest + 2 * index, 3, "%02x", hash[index]);
    return digest;
}

static int starts(const char *problem, const char *word) {
    return strncmp(problem, word, strlen(word)) == 0;
}

static void t_the_fixtures_are_valid_catalogs(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&kept, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_check(&swapped, &report), EVCAT_OK);
}

static void t_kinds_kept_in_place_with_their_hashes_pass(ctest_t *test) {
    CHECK_EQ_STR(test, listing_kinds_moved(&kept, with_wake_line(wake_digest())), "");
}

static void t_a_kind_that_moved_is_found(ctest_t *test) {
    CHECK(test, starts(listing_kinds_moved(&swapped, with_wake_line(wake_digest())), "moved"));
}

static void t_an_entry_whose_hash_changed_is_found(ctest_t *test) {
    char other[2 * EVCAT_HASH_BYTES + 1];
    memcpy(other, wake_digest(), sizeof other);
    other[0] = other[0] == '0' ? '1' : '0';
    CHECK(test, starts(listing_kinds_moved(&kept, with_wake_line(other)), "changed"));
}

static void t_a_text_without_entry_lines_is_refused(ctest_t *test) {
    const char *empty = "lock 1 fixture.kept 1\nhead 0 0\n";
    listing_text before = {(const unsigned char *)empty, strlen(empty)};
    CHECK(test, starts(listing_kinds_moved(&kept, before), "no entry line"));
}

static void t_a_wake_kind_naming_another_entry_is_found(ctest_t *test) {
    uint16_t tick_kind = FIXTURE_SCOPE * EV_SCOPE_KINDS + 0;
    CHECK(test, starts(listing_lock_stale(&kept, with_wake_line(wake_digest()), tick_kind), "the wake kind"));
}

static void t_a_lock_with_the_old_tick_line_is_stale(ctest_t *test) {
    uint16_t wake_kind = FIXTURE_SCOPE * EV_SCOPE_KINDS + 1;
    CHECK(test, starts(listing_lock_stale(&kept, with_wake_line(wake_digest()), wake_kind), "no line"));
}

CTEST_SUITE("listing_kit",
            {"the_fixtures_are_valid_catalogs", t_the_fixtures_are_valid_catalogs},
            {"kinds_kept_in_place_with_their_hashes_pass", t_kinds_kept_in_place_with_their_hashes_pass},
            {"a_kind_that_moved_is_found", t_a_kind_that_moved_is_found},
            {"an_entry_whose_hash_changed_is_found", t_an_entry_whose_hash_changed_is_found},
            {"a_text_without_entry_lines_is_refused", t_a_text_without_entry_lines_is_refused},
            {"a_wake_kind_naming_another_entry_is_found", t_a_wake_kind_naming_another_entry_is_found},
            {"a_lock_with_the_old_tick_line_is_stale", t_a_lock_with_the_old_tick_line_is_stale})
