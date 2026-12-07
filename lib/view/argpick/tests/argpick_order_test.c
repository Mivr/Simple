#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

enum { READERS = 20 };

static const char *const words[] = {"one", "two"};
static const args_keys table = {.names = words, .count = 2};
static const argpick_choice choice_setup = {.words = &table};
static const argpick_map map_setup = {.keys = &table};
static const argpick_ids ids_setup = {.least = 0, .most = 4};
static const argpick_list list_setup = {.words = &table, .most = 4};
static const argpick_walk walk_setup = {.keys = &table, .most = 4};

typedef struct order_reader {
    kit_kind kind;
    kit_reader read;
    const void *setup;
    const char *passing;
} order_reader;

static const order_reader readers[READERS] = {
    {KIT_REF, {.ref = argpick_shift_person}, NULL, "{\"v\":1}"},
    {KIT_REF, {.ref = argpick_labour_person}, NULL, "{\"v\":\"a@b\"}"},
    {KIT_REF, {.ref = argpick_payee}, NULL, "{\"v\":2}"},
    {KIT_REF, {.ref = argpick_category}, NULL, "{\"v\":\"Drinks\"}"},
    {KIT_REF, {.ref = argpick_account}, NULL, "{\"v\":\"3\"}"},
    {KIT_REF, {.ref = argpick_close_account}, NULL, "{\"v\":\"main\"}"},
    {KIT_REF, {.ref = argpick_device}, NULL, "{\"v\":\"4\"}"},
    {KIT_REF, {.ref = argpick_position}, NULL, "{\"v\":\"Bar\"}"},
    {KIT_REF, {.ref = argpick_brand}, NULL, "{\"v\":\"Club\"}"},
    {KIT_REF, {.ref = argpick_series}, NULL, "{\"v\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}"},
    {KIT_CHOICE, {.choice = argpick_folded_word}, &choice_setup, "{\"v\":\"ONE\"}"},
    {KIT_CHOICE, {.choice = argpick_ascii_word}, &choice_setup, "{\"v\":\"Two\"}"},
    {KIT_CHOICE, {.choice = argpick_exact_word}, &choice_setup, "{\"v\":\"one\"}"},
    {KIT_MAP, {.map = argpick_pieces}, &map_setup, "{\"v\":{\"one\":1}}"},
    {KIT_MAP, {.map = argpick_amounts}, &map_setup, "{\"v\":{\"two\":0.05}}"},
    {KIT_MAP, {.map = argpick_figures}, &map_setup, "{\"v\":{\"one\":\"1.00\"}}"},
    {KIT_MAP, {.map = argpick_confidence}, &map_setup, "{\"v\":{\"one\":1}}"},
    {KIT_IDS, {.ids = argpick_distinct_ids}, &ids_setup, "{\"v\":[1,2]}"},
    {KIT_WALK, {.walk = argpick_records}, &walk_setup, "{\"v\":[{\"one\":1}]}"},
    {KIT_LIST, {.list = argpick_names}, &list_setup, "{\"v\":[\"one\"]}"},
};

static const args_field any_field = {.name = "v", .missing = "m", .wrong = "w", .bad = "b", .low = 1, .high = 16};

typedef union order_value {
    args_ref ref;
    argpick_choice choice;
    argpick_map map;
    argpick_ids ids;
    argpick_list list;
    argpick_walk walk;
} order_value;

static void prepare(const order_reader *entry, order_value *value) {
    memset(value, 0, sizeof *value);
    if (entry->kind == KIT_CHOICE) value->choice = choice_setup;
    if (entry->kind == KIT_MAP) value->map = map_setup;
    if (entry->kind == KIT_IDS) value->ids = ids_setup;
    if (entry->kind == KIT_LIST) value->list = list_setup;
    if (entry->kind == KIT_WALK) value->walk = walk_setup;
}

static args_rc call_table(const order_reader *entry, args_reader *reader, const args_field *field, order_value *value) {
    switch (entry->kind) {
    case KIT_MAP: return entry->read.map(reader, field, value == NULL ? NULL : &value->map);
    case KIT_IDS: return entry->read.ids(reader, field, value == NULL ? NULL : &value->ids);
    case KIT_LIST: return entry->read.list(reader, field, value == NULL ? NULL : &value->list);
    default: return entry->read.walk(reader, field, value == NULL ? NULL : &value->walk);
    }
}

static args_rc call(const order_reader *entry, args_reader *reader, const args_field *field, order_value *value) {
    if (entry->kind == KIT_REF) return entry->read.ref(reader, field, value == NULL ? NULL : &value->ref);
    if (entry->kind == KIT_CHOICE) return entry->read.choice(reader, field, value == NULL ? NULL : &value->choice);
    return call_table(entry, reader, field, value);
}

static void t_every_reader_passes_and_writes_no_text(ctest_t *test) {
    for (size_t index = 0; index < READERS; index++) {
        order_value value;
        args_reader *reader = argpick_kit_open(readers[index].passing);
        prepare(&readers[index], &value);
        CHECK_EQ_U64(test, call(&readers[index], reader, &any_field, &value), ARGS_GIVEN);
        CHECK(test, !args_failing(reader));
        CHECK_EQ_STR(test, argpick_kit_text(), "");
    }
}

static void t_every_reader_does_nothing_once_the_reader_failed(ctest_t *test) {
    for (size_t index = 0; index < READERS; index++) {
        order_value value;
        order_value before;
        args_reader *reader = argpick_kit_open(readers[index].passing);
        prepare(&readers[index], &value);
        before = value;
        args_fail(reader, "first");
        CHECK_EQ_U64(test, call(&readers[index], reader, &any_field, &value), ARGS_FAILED);
        CHECK(test, memcmp(&value, &before, sizeof value) == 0);
        CHECK_EQ_STR(test, argpick_kit_text(), "first");
    }
}

static void check_silent_failure(ctest_t *test, const order_reader *entry, const args_field *field, bool with_value) {
    order_value value;
    args_reader *reader = argpick_kit_open(entry->passing);
    prepare(entry, &value);
    CHECK_EQ_U64(test, call(entry, reader, field, with_value ? &value : NULL), ARGS_FAILED);
    CHECK(test, args_failing(reader));
    CHECK_EQ_STR(test, argpick_kit_text(), "");
}

static void t_every_reader_fails_without_text_for_a_missing_pointer(ctest_t *test) {
    static const args_field no_name = {.name = NULL, .wrong = "w", .low = 1, .high = 16};
    for (size_t index = 0; index < READERS; index++) {
        order_value value;
        prepare(&readers[index], &value);
        check_silent_failure(test, &readers[index], &any_field, false);
        check_silent_failure(test, &readers[index], NULL, true);
        check_silent_failure(test, &readers[index], &no_name, true);
        CHECK_EQ_U64(test, call(&readers[index], NULL, &any_field, &value), ARGS_FAILED);
    }
}

static void t_every_table_reader_fails_without_text_for_a_missing_table(ctest_t *test) {
    for (size_t index = 0; index < READERS; index++) {
        order_value value;
        args_reader *reader = argpick_kit_open(readers[index].passing);
        if (readers[index].kind == KIT_REF || readers[index].kind == KIT_IDS) continue;
        memset(&value, 0, sizeof value);
        CHECK_EQ_U64(test, call(&readers[index], reader, &any_field, &value), ARGS_FAILED);
        CHECK_EQ_STR(test, argpick_kit_text(), "");
    }
}

static void t_every_reader_answers_missing_and_absent_from_the_field(ctest_t *test) {
    static const args_field optional = {.name = "v", .wrong = "w", .low = 1, .high = 16};
    for (size_t index = 0; index < READERS; index++) {
        order_value value;
        prepare(&readers[index], &value);
        CHECK_EQ_U64(test, call(&readers[index], argpick_kit_open("{}"), &any_field, &value), ARGS_FAILED);
        CHECK_EQ_STR(test, argpick_kit_text(), "m");
        CHECK_EQ_U64(test, call(&readers[index], argpick_kit_open("{\"w\":1}"), &optional, &value), ARGS_ABSENT);
        CHECK_EQ_STR(test, argpick_kit_text(), "");
    }
}

static void t_every_reader_answers_a_wrong_type_with_wrong(ctest_t *test) {
    for (size_t index = 0; index < READERS; index++) {
        order_value value;
        prepare(&readers[index], &value);
        CHECK_EQ_U64(test, call(&readers[index], argpick_kit_open("{\"v\":true}"), &any_field, &value), ARGS_FAILED);
        CHECK_EQ_STR(test, argpick_kit_text(), "w");
    }
}

CTEST_SUITE("argpick_order",
            {"every_reader_passes_and_writes_no_text", t_every_reader_passes_and_writes_no_text},
            {"every_reader_does_nothing_once_the_reader_failed", t_every_reader_does_nothing_once_the_reader_failed},
            {"every_reader_fails_without_text_for_a_missing_pointer",
             t_every_reader_fails_without_text_for_a_missing_pointer},
            {"every_table_reader_fails_without_text_for_a_missing_table",
             t_every_table_reader_fails_without_text_for_a_missing_table},
            {"every_reader_answers_missing_and_absent_from_the_field",
             t_every_reader_answers_missing_and_absent_from_the_field},
            {"every_reader_answers_a_wrong_type_with_wrong", t_every_reader_answers_a_wrong_type_with_wrong})
