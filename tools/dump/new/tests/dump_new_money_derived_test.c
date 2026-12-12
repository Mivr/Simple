#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/golden/money_dump.h"
#include "tools/dump/new/golden/rich_dump.h"
#include "tools/dump/new/tests/dumpkit.h"

enum {
    LINE_BYTES = 4096,
    KIND_PAYMENT_OVERDUE = 3073,
    KIND_CARD_GAP = 3074,
    KIND_INVOICE_UNPAID = 3585,
    KIND_MONTH_FIRST = 4097,
    KIND_MONTH_LAST = 4100,
    KIND_MONTH_CHANGED = 4101,
    RAISED_IN_FIXTURE = 6
};

typedef struct raise_family {
    const char *raised;
    const char *counts;
    size_t found;
} raise_family;

static char expected[LINE_BYTES];
static char rest[LINE_BYTES];

static bool derived_has(const char *line) {
    for (size_t index = 0; index < dumpkit_derived_count(); index++) {
        if (strcmp(dumpkit_derived_line(index), line) == 0) return true;
    }
    return false;
}

static bool golden_has(const unsigned char *golden, size_t length, const char *line) {
    size_t lines = dumpkit_golden_count(golden, length);
    for (size_t index = 0; index < lines; index++) {
        if (strcmp(dumpkit_golden_line(golden, length, index), line) == 0) return true;
    }
    return false;
}

static size_t golden_prefix(const unsigned char *golden, size_t length, const char *prefix) {
    size_t lines = dumpkit_golden_count(golden, length);
    size_t found = 0;
    for (size_t index = 0; index < lines; index++) {
        if (strncmp(dumpkit_golden_line(golden, length, index), prefix, strlen(prefix)) == 0) found++;
    }
    return found;
}

static raise_family *family_of(raise_family *families, unsigned long kind) {
    if (kind == KIND_PAYMENT_OVERDUE || kind == KIND_CARD_GAP) return &families[0];
    if (kind == KIND_INVOICE_UNPAID) return &families[1];
    if (kind == KIND_MONTH_CHANGED) return &families[3];
    return kind >= KIND_MONTH_FIRST && kind <= KIND_MONTH_LAST ? &families[2] : NULL;
}

static bool raise_of_record(raise_family *families, const char *record, char *into) {
    const char *kind = strstr(record, " kind=");
    const char *subject = strstr(record, " subject=");
    raise_family *family = kind == NULL ? NULL : family_of(families, strtoul(kind + 6, NULL, 10));
    if (family == NULL || subject == NULL) return false;
    family->found++;
    snprintf(into, LINE_BYTES, "%s kind=%lu subject=%.32s", family->raised, strtoul(kind + 6, NULL, 10), subject + 9);
    return true;
}

static size_t raised_records(raise_family *families) {
    size_t lines = dumpkit_golden_count(golden_money_dump, golden_money_dump_len);
    size_t raised = 0;
    for (size_t index = 0; index < lines; index++) {
        const char *line = dumpkit_golden_line(golden_money_dump, golden_money_dump_len, index);
        if (strncmp(line, "notify.record ", 14) != 0 || !raise_of_record(families, line, expected)) continue;
        if (derived_has(expected)) raised++;
    }
    return raised;
}

static void t_raised_sets_equal_notify_raised_of_the_old_dump(ctest_t *test) {
    dump_new_report report;
    raise_family families[] = {{"payreq.raised", "payreq.counts raised=", 0}, {"watch.raised", "watch.counts raised=", 0},
                               {"monthcheck.raised", "monthcheck.counts raised=", 0},
                               {"monthchange.raised", "monthchange.counts raised=", 0}};
    CHECK(test, dumpkit_prepare_money());
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, raised_records(families), RAISED_IN_FIXTURE);
    for (size_t family = 0; family < sizeof families / sizeof families[0]; family++) {
        CHECK_EQ_U64(test, dumpkit_count_prefix(families[family].raised), families[family].found);
        snprintf(expected, sizeof expected, "%s%zu pending=0 pending_full=0 ignored=0", families[family].counts, families[family].found);
        CHECK(test, derived_has(expected));
    }
}

static void rekey(const char *line, const char *from, const char *into) {
    size_t skip = strlen(from);
    snprintf(expected, sizeof expected, "%s%s", into, strncmp(line, from, skip) == 0 ? line + skip : "");
}

static void rename_field(const char *from, const char *into) {
    char *field = strstr(expected, from);
    if (field == NULL) return;
    snprintf(rest, sizeof rest, "%s", field + strlen(from));
    snprintf(field, sizeof expected - (size_t)(field - expected), "%s%s", into, rest);
}

static size_t copied_lines(const unsigned char *golden, size_t length, const char *from, const char *into) {
    size_t copied = 0;
    for (size_t index = 0; index < dumpkit_derived_count(); index++) {
        if (strncmp(dumpkit_derived_line(index), from, strlen(from)) != 0) continue;
        rekey(dumpkit_derived_line(index), from, into);
        rename_field(" lane=", " register=");
        if (golden_has(golden, length, expected)) copied++;
    }
    return copied;
}

static void t_the_venue_copy_of_money_matches_the_old_money_lines(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumpkit_prepare_money());
    dumpkit_set_families(DUMP_NEW_VENUE | DUMP_NEW_MONEY);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, copied_lines(golden_money_dump, golden_money_dump_len, "money.venue_hour ", "money.sales_hour "),
                 golden_prefix(golden_money_dump, golden_money_dump_len, "money.sales_hour "));
    CHECK_EQ_U64(test, dumpkit_count_prefix("money.venue_hour "), golden_prefix(golden_money_dump, golden_money_dump_len, "money.sales_hour "));
    CHECK_EQ_U64(test, copied_lines(golden_money_dump, golden_money_dump_len, "money.venue_device device=", "books.device id="),
                 golden_prefix(golden_money_dump, golden_money_dump_len, "books.device "));
    CHECK_EQ_U64(test, dumpkit_count_prefix("money.venue_device "), golden_prefix(golden_money_dump, golden_money_dump_len, "books.device "));
    CHECK(test, derived_has("money.venue_night night=20787 source=1 final=0"));
    CHECK(test, derived_has("money.venue_night night=20788 source=2 final=1"));
}

static void t_the_money_copy_of_the_venue_matches_the_old_venue_lines(ctest_t *test) {
    dump_new_report report;
    CHECK(test, dumpkit_prepare_rich());
    dumpkit_set_families(DUMP_NEW_MONEY);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, copied_lines(golden_rich_dump, golden_rich_dump_len, "money_venue.event ", "calendar.event "),
                 golden_prefix(golden_rich_dump, golden_rich_dump_len, "calendar.event "));
    CHECK_EQ_U64(test, dumpkit_count_prefix("money_venue.event "), golden_prefix(golden_rich_dump, golden_rich_dump_len, "calendar.event "));
    CHECK_EQ_U64(test, copied_lines(golden_rich_dump, golden_rich_dump_len, "money_venue.person ", "people.person "),
                 golden_prefix(golden_rich_dump, golden_rich_dump_len, "people.person "));
    CHECK_EQ_U64(test, dumpkit_count_prefix("money_venue.person "), golden_prefix(golden_rich_dump, golden_rich_dump_len, "people.person "));
}

CTEST_SUITE("dump_new_money_derived",
            {"raised_sets_equal_notify_raised_of_the_old_dump", t_raised_sets_equal_notify_raised_of_the_old_dump},
            {"the_venue_copy_of_money_matches_the_old_money_lines", t_the_venue_copy_of_money_matches_the_old_money_lines},
            {"the_money_copy_of_the_venue_matches_the_old_venue_lines", t_the_money_copy_of_the_venue_matches_the_old_venue_lines})
