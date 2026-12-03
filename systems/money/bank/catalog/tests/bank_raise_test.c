#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/catalog/tests/bank_kit.h"

static void t_the_own_bank_raise_refused_holds_kind_and_subject(ctest_t *test) {
    const ev_entry *entry = &bank_raise_refused_entry;
    CHECK_EQ_STR(test, entry->name, "bank.raise_refused");
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, entry->field_count, 3);
    CHECK_EQ_STR(test, entry->fields[0].name, "subject");
    CHECK_EQ_U64(test, entry->fields[0].count, BANK_SUBJECT_BYTES);
    CHECK_EQ_STR(test, entry->fields[1].name, "kind");
    CHECK_EQ_I64(test, entry->fields[1].scalar, EV_U16);
    CHECK_EQ_U64(test, sizeof(bank_raise_refused), 24);
}

static void t_raise_refused_kind_is_one_of_the_two_bank_notification_kinds(ctest_t *test) {
    const ev_entry *entry = &bank_raise_refused_entry;
    CHECK_EQ_I64(test, bank_kit_with(entry, "kind", BANK_NOTIFY_PAYMENT_OVERDUE - 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, bank_kit_with(entry, "kind", BANK_NOTIFY_PAYMENT_OVERDUE), EVCAT_VALID);
    CHECK_EQ_I64(test, bank_kit_with(entry, "kind", BANK_NOTIFY_CARD_GAP), EVCAT_VALID);
    CHECK_EQ_I64(test, bank_kit_with(entry, "kind", BANK_NOTIFY_CARD_GAP + 1), EVCAT_OUT_OF_RANGE);
}

static void t_the_notification_kinds_hold_the_old_values(ctest_t *test) {
    CHECK_EQ_U64(test, BANK_NOTIFY_PAYMENT_OVERDUE, 0x0C01);
    CHECK_EQ_U64(test, BANK_NOTIFY_CARD_GAP, 0x0C02);
}

static void t_any_subject_bytes_are_taken(ctest_t *test) {
    bank_kit_payload payload;
    bank_kit_baseline(&bank_raise_refused_entry, &payload);
    memset(payload.bytes, 0xFF, BANK_SUBJECT_BYTES);
    CHECK_EQ_I64(test, bank_kit_judge(&bank_raise_refused_entry, &payload), EVCAT_VALID);
}

static void t_a_raise_refused_with_a_reserved_byte_set_is_refused(ctest_t *test) {
    bank_kit_payload payload;
    bank_kit_baseline(&bank_raise_refused_entry, &payload);
    payload.bytes[offsetof(bank_raise_refused, reserved) + 5] = 1;
    CHECK_EQ_I64(test, bank_kit_judge(&bank_raise_refused_entry, &payload), EVCAT_NOT_ZERO);
}

static void t_a_raise_refused_is_not_forwarded_to_other_systems(ctest_t *test) {
    CHECK_EQ_I64(test, bank_raise_refused_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, bank_raise_refused_entry.use, EV_CONSUMED);
    CHECK(test, strncmp(bank_raise_refused_entry.name, "bank.", 5) == 0);
}

CTEST_SUITE("bank_raise",
            {"the_own_bank_raise_refused_holds_kind_and_subject", t_the_own_bank_raise_refused_holds_kind_and_subject},
            {"raise_refused_kind_is_one_of_the_two_bank_notification_kinds",
             t_raise_refused_kind_is_one_of_the_two_bank_notification_kinds},
            {"the_notification_kinds_hold_the_old_values", t_the_notification_kinds_hold_the_old_values},
            {"any_subject_bytes_are_taken", t_any_subject_bytes_are_taken},
            {"a_raise_refused_with_a_reserved_byte_set_is_refused",
             t_a_raise_refused_with_a_reserved_byte_set_is_refused},
            {"a_raise_refused_is_not_forwarded_to_other_systems", t_a_raise_refused_is_not_forwarded_to_other_systems})
