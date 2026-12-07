#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/golden/money_dump.h"
#include "tools/dump/new/golden/rich_dump.h"
#include "tools/dump/new/tests/dumpkit.h"

enum { FIELD_BYTES = 512, KEY_BYTES = 64 };

typedef struct golden_text {
    const unsigned char *bytes;
    size_t length;
} golden_text;

typedef struct copy_pair {
    const char *copy;
    const char *owner;
    bool whole;
} copy_pair;

typedef struct copy_tally {
    size_t copies;
    size_t matched;
    size_t owners;
} copy_tally;

static char field[FIELD_BYTES];
static char owner_key[KEY_BYTES];

static size_t field_end(const char *line, size_t start) {
    size_t place = start;
    bool quoted = false;
    while (line[place] != '\0' && (quoted || line[place] != ' ')) {
        if (line[place] == '\\' && line[place + 1u] != '\0') place++;
        else if (line[place] == '"') quoted = !quoted;
        place++;
    }
    return place;
}

static bool golden_holds(const char *golden, const char *wanted) {
    size_t length = strlen(wanted);
    const char *found = strstr(golden, wanted);
    while (found != NULL && found[length] != ' ' && found[length] != '\0') found = strstr(found + 1, wanted);
    return found != NULL;
}

static bool fields_held(const char *copy, const char *golden) {
    size_t start = strcspn(copy, " ");
    while (copy[start] == ' ') {
        size_t end = field_end(copy, start + 1u);
        if (end - start >= sizeof field) return false;
        memcpy(field, copy + start, end - start);
        field[end - start] = '\0';
        if (!golden_holds(golden, field)) return false;
        start = end;
    }
    return true;
}

static bool owner_line_holds(golden_text golden, const char *copy, size_t *owners) {
    size_t lines = dumpkit_golden_count(golden.bytes, golden.length);
    bool held = false;
    *owners = 0;
    for (size_t index = 0; index < lines; index++) {
        const char *line = dumpkit_golden_line(golden.bytes, golden.length, index);
        if (strncmp(line, owner_key, strlen(owner_key)) != 0) continue;
        (*owners)++;
        if (fields_held(copy, line)) held = true;
    }
    return held;
}

static copy_tally tally_of(golden_text golden, const copy_pair *pair) {
    copy_tally tally = {0, 0, 0};
    snprintf(owner_key, sizeof owner_key, "%s ", pair->owner);
    for (size_t index = 0; index < dumpkit_derived_count(); index++) {
        const char *line = dumpkit_derived_line(index);
        if (strncmp(line, pair->copy, strlen(pair->copy)) != 0 || line[strlen(pair->copy)] != ' ') continue;
        tally.copies++;
        if (owner_line_holds(golden, line, &tally.owners)) tally.matched++;
    }
    return tally;
}

static void check_pairs(ctest_t *test, golden_text golden, const copy_pair *pairs, size_t count) {
    for (size_t index = 0; index < count; index++) {
        copy_tally tally = tally_of(golden, &pairs[index]);
        CHECK(test, tally.copies > 0);
        CHECK_EQ_U64(test, tally.matched, tally.copies);
        if (pairs[index].whole) CHECK_EQ_U64(test, tally.copies, tally.owners);
        if (tally.matched != tally.copies) fprintf(stderr, "copy %s: %zu of %zu held\n", pairs[index].copy, tally.matched, tally.copies);
    }
}

static void t_the_venue_copy_of_outside_matches_the_old_venue_lines(ctest_t *test) {
    static const copy_pair pairs[] = {{"outside_venue.event", "calendar.event", true},
                                      {"outside_venue.series", "calendar.series", true},
                                      {"outside_venue.record", "reservations.record", true},
                                      {"outside_venue.change", "reservations.change", true}};
    dump_new_report report;
    golden_text golden = {golden_rich_dump, golden_rich_dump_len};
    CHECK(test, dumpkit_prepare_rich());
    dumpkit_set_families(DUMP_NEW_OUTSIDE);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    check_pairs(test, golden, pairs, sizeof pairs / sizeof pairs[0]);
}

static void t_the_money_copy_of_outside_matches_the_old_money_lines(ctest_t *test) {
    static const copy_pair pairs[] = {{"outside_money.item", "pos.item", true},
                                      {"outside_money.group", "pos.group", true},
                                      {"outside_money.category", "pos.category", true},
                                      {"outside_money.change", "pos.change", true},
                                      {"outside_money.receipt", "money.sales_receipt", true},
                                      {"outside_money.sales_night", "money.sales_night", false},
                                      {"outside_money.card_night", "bank.card_night", true},
                                      {"outside_money.wallet", "bank.wallet", true}};
    dump_new_report report;
    golden_text golden = {golden_money_dump, golden_money_dump_len};
    CHECK(test, dumpkit_prepare_money());
    dumpkit_set_families(DUMP_NEW_OUTSIDE);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    check_pairs(test, golden, pairs, sizeof pairs / sizeof pairs[0]);
}

typedef struct count_pair {
    const char *copy_field;
    const char *owner;
    const char *owner_field;
} count_pair;

static char copy_value[KEY_BYTES];
static char owner_value[KEY_BYTES];

static bool value_of(const char *line, const char *name, char *into) {
    char wanted[KEY_BYTES];
    const char *found;
    size_t length;
    snprintf(wanted, sizeof wanted, " %s=", name);
    found = strstr(line, wanted);
    if (found == NULL) return false;
    found += strlen(wanted);
    length = strcspn(found, " ");
    if (length >= KEY_BYTES) return false;
    memcpy(into, found, length);
    into[length] = '\0';
    return true;
}

static const char *derived_starting(const char *key) {
    for (size_t index = 0; index < dumpkit_derived_count(); index++) {
        if (strncmp(dumpkit_derived_line(index), key, strlen(key)) == 0) return dumpkit_derived_line(index);
    }
    return "";
}

static const char *golden_starting(golden_text golden, const char *key) {
    for (size_t index = 0; index < dumpkit_golden_count(golden.bytes, golden.length); index++) {
        const char *line = dumpkit_golden_line(golden.bytes, golden.length, index);
        if (strncmp(line, key, strlen(key)) == 0) return line;
    }
    return "";
}

typedef struct counts_case {
    golden_text golden;
    const char *copy_key;
} counts_case;

static void check_counts(ctest_t *test, counts_case where, const count_pair *pairs, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK(test, value_of(derived_starting(where.copy_key), pairs[index].copy_field, copy_value));
        CHECK(test, value_of(golden_starting(where.golden, pairs[index].owner), pairs[index].owner_field, owner_value));
        CHECK_EQ_STR(test, copy_value, owner_value);
    }
}

static void t_the_venue_copy_counts_equal_the_old_counts(ctest_t *test) {
    static const count_pair pairs[] = {{"events", "calendar.counts ", "events"}, {"series", "calendar.counts ", "series"},
                                       {"records", "reservations.counts ", "records"},
                                       {"last_change", "reservations.counts ", "last_change"},
                                       {"waiting", "reservations.counts ", "waiting"},
                                       {"failed", "reservations.counts ", "failed"},
                                       {"bookings_waiting", "reservations.counts ", "bookings_waiting"}};
    dump_new_report report;
    golden_text golden = {golden_rich_dump, golden_rich_dump_len};
    CHECK(test, dumpkit_prepare_rich());
    dumpkit_set_families(DUMP_NEW_OUTSIDE);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    check_counts(test, (counts_case){golden, "outside_venue.counts "}, pairs, sizeof pairs / sizeof pairs[0]);
}

static void t_the_money_copy_counts_equal_the_old_counts(ctest_t *test) {
    static const count_pair pairs[] = {{"items", "pos.counts ", "items"}, {"groups", "pos.counts ", "groups"},
                                       {"changes", "pos.counts ", "changes"}, {"unapplied", "pos.counts ", "unapplied"},
                                       {"kept", "money.sales_counts ", "kept"},
                                       {"sales_taken_up_to", "money.sales_counts ", "taken_up_to"},
                                       {"card_taken_up_to", "bank.card_counts ", "taken_up_to"},
                                       {"card_newest", "bank.card_counts ", "newest"},
                                       {"wallets", "bank.wallet_counts ", "wallets"},
                                       {"newest_txn", "bank.wallet_counts ", "newest_txn"}};
    dump_new_report report;
    golden_text golden = {golden_money_dump, golden_money_dump_len};
    CHECK(test, dumpkit_prepare_money());
    dumpkit_set_families(DUMP_NEW_OUTSIDE);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    check_counts(test, (counts_case){golden, "outside_money.counts "}, pairs, sizeof pairs / sizeof pairs[0]);
}

CTEST_SUITE("dump_new_outside_copy",
            {"the_venue_copy_of_outside_matches_the_old_venue_lines", t_the_venue_copy_of_outside_matches_the_old_venue_lines},
            {"the_money_copy_of_outside_matches_the_old_money_lines", t_the_money_copy_of_outside_matches_the_old_money_lines},
            {"the_venue_copy_counts_equal_the_old_counts", t_the_venue_copy_counts_equal_the_old_counts},
            {"the_money_copy_counts_equal_the_old_counts", t_the_money_copy_counts_equal_the_old_counts})
