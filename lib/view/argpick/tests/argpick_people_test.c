#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

static const char shift_text[] = "person must be a person id or an email";
static const char labour_text[] = "person: give a person id or email from people.";
static const char payee_text[] = "payee: give a person id or email from people.";

static const args_field shift_field = {
    .name = "person", .missing = shift_text, .wrong = shift_text, .low = 1, .high = 4294967295};
static const args_field labour_field = {.name = "person", .wrong = labour_text, .low = 1, .high = 4294967295};
static const args_field payee_field = {.name = "payee", .wrong = payee_text, .low = 1, .high = 1000000000};

static const kit_row person_rows[] = {
    {"{\"person\":1}", ARGS_GIVEN, "", "number=1"},
    {"{\"person\":4294967295}", ARGS_GIVEN, "", "number=4294967295"},
    {"{\"person\":\"ana@example.test\"}", ARGS_GIVEN, "", "name=ana@example.test"},
    {"{\"person\":\"Ana@Example.TEST\"}", ARGS_GIVEN, "", "name=Ana@Example.TEST"},
    {"{\"person\":\" ana@example.test \"}", ARGS_GIVEN, "", "name= ana@example.test "},
    {"{\"person\":\"@\"}", ARGS_GIVEN, "", "name=@"},
    {"{\"person\":\"17@\"}", ARGS_GIVEN, "", "name=17@"},
    {"{\"person\":\"\\u0430\\u043d\\u0430@x\"}", ARGS_GIVEN, "", "name=\xd0\xb0\xd0\xbd\xd0\xb0@x"},
};

static const char *const person_refused[] = {
    "{\"person\":0}",    "{\"person\":4294967296}", "{\"person\":18446744073709551615}",
    "{\"person\":18446744073709551616}", "{\"person\":-1}", "{\"person\":-0}", "{\"person\":1.0}",
    "{\"person\":1e2}",  "{\"person\":\"17\"}",     "{\"person\":\"\"}", "{\"person\":\"ana.example.test\"}",
    "{\"person\":null}", "{\"person\":true}",       "{\"person\":[1]}",  "{\"person\":{\"id\":1}}",
};

static kit_row refused_storage[sizeof person_refused / sizeof person_refused[0]];

static const char *refused_rows(kit_reader read, const args_field *field, const char *text) {
    kit_row *rows = refused_storage;
    kit_table table = {KIT_REF, read, field, NULL, rows, sizeof refused_storage / sizeof refused_storage[0]};
    for (size_t index = 0; index < table.count; index++) {
        rows[index] = (kit_row){person_refused[index], ARGS_FAILED, text, NULL};
    }
    return kit_rows(&table);
}

static void t_shift_person_takes_an_id_up_to_2_32_or_a_text_with_an_at(ctest_t *test) {
    kit_table table = {KIT_REF, {.ref = argpick_shift_person}, &shift_field, NULL, person_rows,
                       sizeof person_rows / sizeof person_rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
    CHECK_EQ_STR(test, refused_rows((kit_reader){.ref = argpick_shift_person}, &shift_field, shift_text), "");
}

static void t_shift_person_missing_answers_the_format_text(ctest_t *test) {
    static const kit_row rows[] = {{"{}", ARGS_FAILED, shift_text, NULL}, {"{\"slot\":1}", ARGS_FAILED, shift_text, NULL}};
    kit_table table = {KIT_REF, {.ref = argpick_shift_person}, &shift_field, NULL, rows, 2};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_labour_person_accepts_the_same_set_as_shifts(ctest_t *test) {
    static const kit_row absent[] = {{"{}", ARGS_ABSENT, "", NULL}};
    kit_table table = {KIT_REF, {.ref = argpick_labour_person}, &labour_field, NULL, person_rows,
                       sizeof person_rows / sizeof person_rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
    CHECK_EQ_STR(test, refused_rows((kit_reader){.ref = argpick_labour_person}, &labour_field, labour_text), "");
    table.rows = absent;
    table.count = 1;
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_payee_takes_nine_digits_or_any_nonempty_text(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"payee\":7}", ARGS_GIVEN, "", "number=7"},
        {"{\"payee\":999999999}", ARGS_GIVEN, "", "number=999999999"},
        {"{\"payee\":\"ana@example.test\"}", ARGS_GIVEN, "", "name=ana@example.test"},
        {"{\"payee\":\"17\"}", ARGS_GIVEN, "", "name=17"},
        {"{\"payee\":\"no at sign\"}", ARGS_GIVEN, "", "name=no at sign"},
        {"{\"payee\":1000000000}", ARGS_FAILED, payee_text, NULL},
        {"{\"payee\":0}", ARGS_FAILED, payee_text, NULL},
        {"{\"payee\":-7}", ARGS_FAILED, payee_text, NULL},
        {"{\"payee\":7.0}", ARGS_FAILED, payee_text, NULL},
        {"{\"payee\":7e0}", ARGS_FAILED, payee_text, NULL},
        {"{\"payee\":\"\"}", ARGS_FAILED, payee_text, NULL},
        {"{\"payee\":null}", ARGS_FAILED, payee_text, NULL},
        {"{\"payee\":[\"x\"]}", ARGS_FAILED, payee_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_payee}, &payee_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_payee_ten_digits_are_refused_even_within_the_range(ctest_t *test) {
    static const args_field wide = {.name = "payee", .wrong = payee_text, .low = 1, .high = 9999999999};
    static const kit_row rows[] = {{"{\"payee\":1000000000}", ARGS_FAILED, payee_text, NULL}};
    kit_table table = {KIT_REF, {.ref = argpick_payee}, &wide, NULL, rows, 1};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

CTEST_SUITE("argpick_people",
            {"shift_person_takes_an_id_up_to_2_32_or_a_text_with_an_at",
             t_shift_person_takes_an_id_up_to_2_32_or_a_text_with_an_at},
            {"shift_person_missing_answers_the_format_text", t_shift_person_missing_answers_the_format_text},
            {"labour_person_accepts_the_same_set_as_shifts", t_labour_person_accepts_the_same_set_as_shifts},
            {"payee_takes_nine_digits_or_any_nonempty_text", t_payee_takes_nine_digits_or_any_nonempty_text},
            {"payee_ten_digits_are_refused_even_within_the_range",
             t_payee_ten_digits_are_refused_even_within_the_range})
