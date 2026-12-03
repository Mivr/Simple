#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/catalog/tests/invoices_kit.h"

static void t_the_own_invoices_raise_refused_holds_kind_and_subject(ctest_t *test) {
    const ev_entry *entry = &invoices_raise_refused_entry;
    CHECK_EQ_STR(test, entry->name, "invoices.raise_refused");
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, entry->field_count, 3);
    CHECK_EQ_STR(test, entry->fields[0].name, "subject");
    CHECK_EQ_U64(test, entry->fields[0].count, INVOICES_SUBJECT_BYTES);
    CHECK_EQ_STR(test, entry->fields[1].name, "kind");
    CHECK_EQ_I64(test, entry->fields[1].scalar, EV_U16);
    CHECK_EQ_U64(test, sizeof(invoices_raise_refused), 24);
}

static void t_raise_refused_kind_is_the_one_invoices_notification_kind(ctest_t *test) {
    const ev_entry *entry = &invoices_raise_refused_entry;
    CHECK_EQ_I64(test, invoices_kit_with(entry, "kind", INVOICES_NOTIFY_UNPAID - 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, invoices_kit_with(entry, "kind", INVOICES_NOTIFY_UNPAID), EVCAT_VALID);
    CHECK_EQ_I64(test, invoices_kit_with(entry, "kind", INVOICES_NOTIFY_UNPAID + 1), EVCAT_OUT_OF_RANGE);
}

static void t_the_notification_kind_holds_the_old_value(ctest_t *test) {
    CHECK_EQ_U64(test, INVOICES_NOTIFY_UNPAID, 0x0E01);
}

static void t_any_subject_bytes_are_taken(ctest_t *test) {
    invoices_kit_payload payload;
    invoices_kit_baseline(&invoices_raise_refused_entry, &payload);
    memset(payload.bytes, 0xFF, INVOICES_SUBJECT_BYTES);
    CHECK_EQ_I64(test, invoices_kit_judge(&invoices_raise_refused_entry, &payload), EVCAT_VALID);
}

static void t_a_raise_refused_with_a_reserved_byte_set_is_refused(ctest_t *test) {
    invoices_kit_payload payload;
    invoices_kit_baseline(&invoices_raise_refused_entry, &payload);
    payload.bytes[offsetof(invoices_raise_refused, reserved) + 5] = 1;
    CHECK_EQ_I64(test, invoices_kit_judge(&invoices_raise_refused_entry, &payload), EVCAT_NOT_ZERO);
}

static void t_a_raise_refused_is_not_forwarded_to_other_systems(ctest_t *test) {
    CHECK_EQ_I64(test, invoices_raise_refused_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, invoices_raise_refused_entry.use, EV_CONSUMED);
    CHECK(test, strncmp(invoices_raise_refused_entry.name, "invoices.", 9) == 0);
}

CTEST_SUITE("invoices_raise",
            {"the_own_invoices_raise_refused_holds_kind_and_subject",
             t_the_own_invoices_raise_refused_holds_kind_and_subject},
            {"raise_refused_kind_is_the_one_invoices_notification_kind",
             t_raise_refused_kind_is_the_one_invoices_notification_kind},
            {"the_notification_kind_holds_the_old_value", t_the_notification_kind_holds_the_old_value},
            {"any_subject_bytes_are_taken", t_any_subject_bytes_are_taken},
            {"a_raise_refused_with_a_reserved_byte_set_is_refused",
             t_a_raise_refused_with_a_reserved_byte_set_is_refused},
            {"a_raise_refused_is_not_forwarded_to_other_systems", t_a_raise_refused_is_not_forwarded_to_other_systems})
