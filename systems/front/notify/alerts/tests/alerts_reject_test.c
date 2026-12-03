#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum { SUBJECT = 31, UNKNOWN_KIND = 0x0C03, RANGE_BELOW = 0x0600, RANGE_ABOVE = 0x1006 };

static bool answered_with(const bench_raise *spec, uint8_t reason) {
    if (alerts_bench_raise(spec, false) != EVTEST_OK || alerts_bench_count() != 1u) return false;
    return alerts_bench_rejected(0, spec, reason);
}

static bool bad_field(const bench_raise *spec) {
    return answered_with(spec, NOTIFY_REJECT_BAD_FIELD);
}

static void t_a_raise_is_rejected_for_each_field_rule(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    CHECK(test, alerts_bench_open());
    spec.night = -1;
    CHECK(test, bad_field(&spec));
    spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, 0);
    CHECK(test, bad_field(&spec));
    spec = alerts_bench_spec(UNKNOWN_KIND, SUBJECT);
    CHECK(test, bad_field(&spec));
    spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    spec.night = INT32_MIN;
    CHECK(test, bad_field(&spec));
    spec.night = INT32_MAX;
    CHECK(test, alerts_bench_raise(&spec, false) == EVTEST_OK);
    CHECK(test, alerts_bench_opened(0, &spec));
}

static void t_a_raise_outside_the_catalog_range_is_not_answered(ctest_t *test) {
    static const uint16_t kinds[] = {0, 1, RANGE_BELOW, RANGE_ABOVE, UINT16_MAX};
    CHECK(test, alerts_bench_open());
    for (uint32_t place = 0; place < sizeof kinds / sizeof kinds[0]; place++) {
        bench_raise spec = alerts_bench_spec(kinds[place], SUBJECT);
        CHECK_EQ_I64(test, alerts_bench_raise(&spec, false), EVTEST_OK);
        CHECK_EQ_U64(test, alerts_bench_count(), 0);
    }
}

static bool titled(const char *title) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    spec.title = title;
    return alerts_bench_raise(&spec, false) == EVTEST_OK && alerts_bench_count() == 1u &&
           alerts_bench_kind(0) == NOTIFY_OPENED;
}

static bool too_long(const char *title) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    spec.title = title;
    return alerts_bench_raise(&spec, false) == EVTEST_INVALID;
}

static bool untitled(const char *title) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    spec.title = title;
    return bad_field(&spec);
}

static void t_the_title_rules_of_a_raise(ctest_t *test) {
    CHECK(test, alerts_bench_open());
    CHECK(test, untitled(""));
    CHECK(test, titled("abcdefghijklmnopqrstuvwxyz012345"));
    CHECK(test, too_long("abcdefghijklmnopqrstuvwxyz0123456"));
    CHECK(test, titled("Фактура 31"));
}

static void t_a_title_with_a_control_or_a_malformed_byte_is_rejected(ctest_t *test) {
    CHECK(test, alerts_bench_open());
    CHECK(test, untitled("Bad \xD0 byte"));
    CHECK(test, untitled("Tab\there"));
    CHECK(test, untitled("Unit\x1Fsep"));
    CHECK(test, titled("Space\x20ok"));
    CHECK(test, untitled("Line\nbreak"));
    CHECK(test, untitled("Del\x7Fhere"));
    CHECK(test, untitled("Over\xC0\x80long"));
    CHECK(test, untitled("Surrogate \xED\xA0\x80"));
}

static void t_an_unknown_kind_inside_the_range_is_rejected_with_its_kind(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(0x0D02, SUBJECT);
    CHECK(test, alerts_bench_open());
    CHECK(test, bad_field(&spec));
    spec.kind = NOTIFY_KIND_FIRST;
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, false), EVTEST_OK);
    CHECK(test, alerts_bench_opened(0, &spec));
}

static void t_a_rejected_raise_changes_nothing_when_folded(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, 0);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 0);
    CHECK_EQ_U64(test, alerts_bench_list()->n_rejected, 1);
}

static bool fill_to_the_cap(void) {
    return alerts_bench_open() && alerts_bench_fill(NOTIFY_CAP);
}

static void t_cap_2048(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, BENCH_NIGHT);
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    CHECK(test, fill_to_the_cap());
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), NOTIFY_CAP);
    CHECK_EQ_U64(test, alerts_free(alerts_bench_list()), 0);
    CHECK(test, answered_with(&spec, NOTIFY_REJECT_LIST_FULL));
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), NOTIFY_CAP);
    CHECK_EQ_U64(test, alerts_bench_list()->n_rejected, 1);
    alerts_bench_subject(subject, BENCH_NIGHT);
    CHECK(test, !alerts_raised(alerts_bench_list(), NOTIFY_KIND_CARD_GAP, subject));
}

static void t_a_raise_of_a_listed_pair_on_a_full_list_is_answered_opened(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, NOTIFY_CAP);
    CHECK(test, fill_to_the_cap());
    spec.title = "Invoice 0000123 not paid";
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, false), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK(test, alerts_bench_opened(0, &spec));
}

static void t_every_raise_is_answered_in_its_step(ctest_t *test) {
    bench_raise good = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    bench_raise bad = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, 0);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_raise(&good, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK_EQ_U64(test, alerts_bench_kind(0), NOTIFY_OPENED);
    CHECK_EQ_I64(test, alerts_bench_raise(&good, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK_EQ_U64(test, alerts_bench_kind(0), NOTIFY_OPENED);
    CHECK_EQ_I64(test, alerts_bench_raise(&bad, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK_EQ_U64(test, alerts_bench_kind(0), NOTIFY_REJECTED);
}

static void t_every_raise_on_a_full_list_is_answered_in_its_step(ctest_t *test) {
    bench_raise fresh = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, BENCH_NIGHT);
    bench_raise listed = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, 1);
    CHECK(test, fill_to_the_cap());
    CHECK_EQ_I64(test, alerts_bench_raise(&fresh, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK_EQ_U64(test, alerts_bench_kind(0), NOTIFY_REJECTED);
    CHECK_EQ_I64(test, alerts_bench_raise(&listed, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK_EQ_U64(test, alerts_bench_kind(0), NOTIFY_OPENED);
}

CTEST_SUITE("alerts_reject",
            {"a_raise_is_rejected_for_each_field_rule", t_a_raise_is_rejected_for_each_field_rule},
            {"a_raise_outside_the_catalog_range_is_not_answered", t_a_raise_outside_the_catalog_range_is_not_answered},
            {"the_title_rules_of_a_raise", t_the_title_rules_of_a_raise},
            {"a_title_with_a_control_or_a_malformed_byte_is_rejected",
             t_a_title_with_a_control_or_a_malformed_byte_is_rejected},
            {"an_unknown_kind_inside_the_range_is_rejected_with_its_kind",
             t_an_unknown_kind_inside_the_range_is_rejected_with_its_kind},
            {"a_rejected_raise_changes_nothing_when_folded", t_a_rejected_raise_changes_nothing_when_folded},
            {"cap_2048", t_cap_2048},
            {"a_raise_of_a_listed_pair_on_a_full_list_is_answered_opened",
             t_a_raise_of_a_listed_pair_on_a_full_list_is_answered_opened},
            {"every_raise_is_answered_in_its_step", t_every_raise_is_answered_in_its_step},
            {"every_raise_on_a_full_list_is_answered_in_its_step", t_every_raise_on_a_full_list_is_answered_in_its_step})
