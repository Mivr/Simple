#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/catalog/tests/books_kit.h"

static void t_the_own_books_raise_refused_holds_kind_and_subject(ctest_t *test) {
    const ev_entry *entry = &books_raise_refused_entry;
    CHECK_EQ_STR(test, entry->name, "books.raise_refused");
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, entry->field_count, 3);
    CHECK_EQ_STR(test, entry->fields[0].name, "subject");
    CHECK_EQ_U64(test, entry->fields[0].count, BOOKS_SUBJECT_BYTES);
    CHECK_EQ_STR(test, entry->fields[1].name, "kind");
    CHECK_EQ_I64(test, entry->fields[1].scalar, EV_U16);
    CHECK_EQ_U64(test, sizeof(books_raise_refused), 24);
}

static void t_raise_refused_kind_is_one_of_the_five_books_notification_kinds(ctest_t *test) {
    const ev_entry *entry = &books_raise_refused_entry;
    CHECK_EQ_I64(test, books_kit_with(entry, "kind", BOOKS_NOTIFY_STATEMENT_MISSING - 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, books_kit_with(entry, "kind", BOOKS_NOTIFY_STATEMENT_MISSING), EVCAT_VALID);
    CHECK_EQ_I64(test, books_kit_with(entry, "kind", BOOKS_NOTIFY_CLOSED_CHANGED), EVCAT_VALID);
    CHECK_EQ_I64(test, books_kit_with(entry, "kind", BOOKS_NOTIFY_CLOSED_CHANGED + 1), EVCAT_OUT_OF_RANGE);
}

static void t_the_notification_kinds_hold_the_old_values(ctest_t *test) {
    CHECK_EQ_U64(test, BOOKS_NOTIFY_STATEMENT_MISSING, 0x1001);
    CHECK_EQ_U64(test, BOOKS_NOTIFY_FISCAL_MISSING, 0x1002);
    CHECK_EQ_U64(test, BOOKS_NOTIFY_UNMATCHED, 0x1003);
    CHECK_EQ_U64(test, BOOKS_NOTIFY_MONTH_OPEN, 0x1004);
    CHECK_EQ_U64(test, BOOKS_NOTIFY_CLOSED_CHANGED, 0x1005);
}

static void t_any_subject_bytes_are_taken(ctest_t *test) {
    books_kit_payload payload;
    books_kit_baseline(&books_raise_refused_entry, &payload);
    memset(payload.bytes, 0xFF, BOOKS_SUBJECT_BYTES);
    CHECK_EQ_I64(test, books_kit_judge(&books_raise_refused_entry, &payload), EVCAT_VALID);
}

static void t_a_raise_refused_with_a_reserved_byte_set_is_refused(ctest_t *test) {
    books_kit_payload payload;
    books_kit_baseline(&books_raise_refused_entry, &payload);
    payload.bytes[offsetof(books_raise_refused, reserved) + 5] = 1;
    CHECK_EQ_I64(test, books_kit_judge(&books_raise_refused_entry, &payload), EVCAT_NOT_ZERO);
}

CTEST_SUITE("books_raise",
            {"the_own_books_raise_refused_holds_kind_and_subject", t_the_own_books_raise_refused_holds_kind_and_subject},
            {"raise_refused_kind_is_one_of_the_five_books_notification_kinds",
             t_raise_refused_kind_is_one_of_the_five_books_notification_kinds},
            {"the_notification_kinds_hold_the_old_values", t_the_notification_kinds_hold_the_old_values},
            {"any_subject_bytes_are_taken", t_any_subject_bytes_are_taken},
            {"a_raise_refused_with_a_reserved_byte_set_is_refused",
             t_a_raise_refused_with_a_reserved_byte_set_is_refused})
