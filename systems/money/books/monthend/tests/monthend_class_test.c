#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static uint8_t fresh(world_class entry) {
    if (!monthend_bench_open()) return BENCH_ODD;
    return world_class_outcome(&entry);
}

static uint8_t again(world_class entry) {
    return world_class_outcome(&entry);
}

static bool eik_at(uint32_t position, const char *expected) {
    world_class key = world_class_of(expected, BOOKS_CLASS_NONE);
    return memcmp(bench_months()->classes[position].eik, key.request.eik, sizeof key.request.eik) == 0;
}

static uint8_t class_of(const char *eik) {
    return monthend_class_of(bench_months(), core_str_from_cstr(eik));
}

static void t_a_class_is_set_by_eik_and_read_back(ctest_t *test) {
    world_class entry = world_class_of(world_eik_short, BOOKS_CLASS_SECURITY);
    books_monthend_class_set set;
    uint32_t length = 0;
    CHECK_EQ_U64(test, fresh(entry), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, monthend_bench_kind(0), BOOKS_MONTHEND_CLASS_SET);
    memcpy(&set, monthend_bench_payload(0, &length), sizeof set);
    CHECK_EQ_MEM(test, set.eik, sizeof set.eik, entry.request.eik, sizeof entry.request.eik);
    CHECK_EQ_U64(test, set.supplier_class, BOOKS_CLASS_SECURITY);
    CHECK_EQ_U64(test, set.person, WORLD_PERSON);
    CHECK_EQ_U64(test, class_of(world_eik_short), BOOKS_CLASS_SECURITY);
    CHECK_EQ_U64(test, class_of(world_eik_long), BOOKS_CLASS_NONE);
    CHECK_EQ_U64(test, class_of(world_eik_other), BOOKS_CLASS_NONE);
    CHECK_EQ_U64(test, bench_months()->n_classes, 1);
    CHECK_EQ_U64(test, bench_months()->classes[0].person, WORLD_PERSON);
}

static void t_the_same_class_gives_nothing_and_another_replaces_it(ctest_t *test) {
    world_class entry = world_class_of(world_eik_long, BOOKS_CLASS_RENT);
    CHECK_EQ_U64(test, fresh(entry), BENCH_ACCEPTED);
    entry.request.call.ticket.person = WORLD_OTHER_PERSON;
    CHECK_EQ_U64(test, again(entry), BENCH_NOTHING);
    entry.request.supplier_class = BOOKS_CLASS_UTILITIES;
    CHECK_EQ_U64(test, again(entry), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, class_of(world_eik_long), BOOKS_CLASS_UTILITIES);
    CHECK_EQ_U64(test, bench_months()->classes[0].person, WORLD_OTHER_PERSON);
    CHECK_EQ_U64(test, bench_months()->n_classes, 1);
}

static void t_class_zero_removes_and_the_row_is_kept(ctest_t *test) {
    CHECK_EQ_U64(test, fresh(world_class_of(world_eik_short, BOOKS_CLASS_NONE)), BENCH_NOTHING);
    CHECK_EQ_U64(test, bench_months()->n_classes, 0);
    CHECK_EQ_U64(test, again(world_class_of(world_eik_short, BOOKS_CLASS_FEES)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again(world_class_of(world_eik_short, BOOKS_CLASS_NONE)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, class_of(world_eik_short), BOOKS_CLASS_NONE);
    CHECK_EQ_U64(test, bench_months()->n_classes, 1);
    CHECK_EQ_U64(test, bench_months()->classes[0].supplier_class, BOOKS_CLASS_NONE);
    CHECK_EQ_U64(test, again(world_class_of(world_eik_short, BOOKS_CLASS_NONE)), BENCH_NOTHING);
    CHECK_EQ_U64(test, again(world_class_of(world_eik_short, BOOKS_CLASS_OTHER)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_months()->n_classes, 1);
}

static void t_classes_stay_in_ascending_eik_order(ctest_t *test) {
    CHECK_EQ_U64(test, fresh(world_class_of(world_eik_short, BOOKS_CLASS_STOCK)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again(world_class_of(world_eik_other, BOOKS_CLASS_MARKETING)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, again(world_class_of(world_eik_long, BOOKS_CLASS_EQUIPMENT)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_months()->n_classes, 3);
    CHECK(test, eik_at(0, world_eik_other));
    CHECK(test, eik_at(1, world_eik_short));
    CHECK(test, eik_at(2, world_eik_long));
    CHECK_EQ_U64(test, class_of(world_eik_short), BOOKS_CLASS_STOCK);
    CHECK_EQ_U64(test, class_of(world_eik_long), BOOKS_CLASS_EQUIPMENT);
    CHECK_EQ_U64(test, class_of(world_eik_other), BOOKS_CLASS_MARKETING);
}

static void t_a_bad_eik_class_person_or_reserved_is_a_bad_field(ctest_t *test) {
    world_class entry = world_class_of(world_eik_short, BOOKS_CLASS_STOCK);
    CHECK_EQ_U64(test, fresh(world_class_of("301122331", BOOKS_CLASS_STOCK)), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(world_class_of("3011223300048", BOOKS_CLASS_STOCK)), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(world_class_of("3011223300", BOOKS_CLASS_STOCK)), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(world_class_of("30112233", BOOKS_CLASS_STOCK)), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(world_class_of("", BOOKS_CLASS_STOCK)), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fresh(world_class_of(world_eik_short, MONTHEND_CLASSES + 1)), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    entry.request.eik[11] = '7';
    CHECK_EQ_U64(test, fresh(entry), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    entry = world_class_of(world_eik_short, BOOKS_CLASS_STOCK);
    entry.request.call.ticket.person = 0;
    CHECK_EQ_U64(test, fresh(entry), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    entry = world_class_of(world_eik_short, BOOKS_CLASS_STOCK);
    entry.request.reserved = 1;
    CHECK_EQ_U64(test, fresh(entry), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    entry = world_class_of(world_eik_short, BOOKS_CLASS_STOCK);
    entry.request.eik_len = 13;
    CHECK_EQ_U64(test, fresh(entry), BOOKS_MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 1);
    CHECK_EQ_U64(test, bench_months()->n_classes, 0);
}

static void t_the_class_selector_reads_only_whole_eiks(ctest_t *test) {
    CHECK_EQ_U64(test, fresh(world_class_of(world_eik_long, BOOKS_CLASS_SERVICES)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, class_of("301122330004"), BOOKS_CLASS_NONE);
    CHECK_EQ_U64(test, class_of("30112233000490"), BOOKS_CLASS_NONE);
    CHECK_EQ_U64(test, class_of(""), BOOKS_CLASS_NONE);
    CHECK_EQ_U64(test, monthend_class_of(NULL, core_str_from_cstr(world_eik_long)), BOOKS_CLASS_NONE);
}

CTEST_SUITE("monthend_class",
    {"a_class_is_set_by_eik_and_read_back", t_a_class_is_set_by_eik_and_read_back},
    {"the_same_class_gives_nothing_and_another_replaces_it", t_the_same_class_gives_nothing_and_another_replaces_it},
    {"class_zero_removes_and_the_row_is_kept", t_class_zero_removes_and_the_row_is_kept},
    {"classes_stay_in_ascending_eik_order", t_classes_stay_in_ascending_eik_order},
    {"a_bad_eik_class_person_or_reserved_is_a_bad_field", t_a_bad_eik_class_person_or_reserved_is_a_bad_field},
    {"the_class_selector_reads_only_whole_eiks", t_the_class_selector_reads_only_whole_eiks})
