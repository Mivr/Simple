#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

static const char category_wrong[] = "category must be a string";
static const char shift_position[] = "position must be a position name; list_positions shows them";
static const char labour_position[] = "position: give a position name from shifts list_positions.";

static const args_field category_field = {.name = "category", .missing = "category is required", .wrong = category_wrong};
static const args_field shift_field = {.name = "position", .missing = shift_position, .wrong = shift_position};
static const args_field labour_field = {.name = "position", .wrong = labour_position};
static const args_field brand_field = {.name = "brand", .wrong = "brand must be a string"};
static const args_field series_field = {.name = "series_id", .wrong = "series_id must be a string"};

static void t_category_keeps_the_name_and_reads_a_key_or_an_id(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"category\":\"Drinks\"}", ARGS_GIVEN, "", "name=Drinks"},
        {"{\"category\":\"new-231\"}", ARGS_GIVEN, "", "name=new-231#4294967527"},
        {"{\"category\":\"new-0\"}", ARGS_GIVEN, "", "name=new-0#4294967296"},
        {"{\"category\":\"new-4294967295\"}", ARGS_GIVEN, "", "name=new-4294967295#8589934591"},
        {"{\"category\":\"17\"}", ARGS_GIVEN, "", "name=17#17"},
        {"{\"category\":\"0017\"}", ARGS_GIVEN, "", "name=0017#17"},
        {"{\"category\":\"4294967295\"}", ARGS_GIVEN, "", "name=4294967295#4294967295"},
        {"{}", ARGS_FAILED, "category is required", NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_category}, &category_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_category_reads_no_number_from_other_texts(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"category\":\"new-05\"}", ARGS_GIVEN, "", "name=new-05"},
        {"{\"category\":\"new-\"}", ARGS_GIVEN, "", "name=new-"},
        {"{\"category\":\"new-4294967296\"}", ARGS_GIVEN, "", "name=new-4294967296"},
        {"{\"category\":\"new-12345678901\"}", ARGS_GIVEN, "", "name=new-12345678901"},
        {"{\"category\":\"New-5\"}", ARGS_GIVEN, "", "name=New-5"},
        {"{\"category\":\"0\"}", ARGS_GIVEN, "", "name=0"},
        {"{\"category\":\"4294967296\"}", ARGS_GIVEN, "", "name=4294967296"},
        {"{\"category\":\"00000000017\"}", ARGS_GIVEN, "", "name=00000000017"},
        {"{\"category\":\" 17\"}", ARGS_GIVEN, "", "name= 17"},
        {"{\"category\":\"\"}", ARGS_GIVEN, "", "name="},
        {"{\"category\":17}", ARGS_FAILED, category_wrong, NULL},
        {"{\"category\":null}", ARGS_FAILED, category_wrong, NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_category}, &category_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_position_takes_a_nonempty_text_as_a_name(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"position\":\"Bar\"}", ARGS_GIVEN, "", "name=Bar"},
        {"{\"position\":\" bar \"}", ARGS_GIVEN, "", "name= bar "},
        {"{\"position\":\"\"}", ARGS_FAILED, shift_position, NULL},
        {"{\"position\":1}", ARGS_FAILED, shift_position, NULL},
        {"{\"position\":null}", ARGS_FAILED, shift_position, NULL},
        {"{}", ARGS_FAILED, shift_position, NULL},
    };
    static const kit_row labour[] = {
        {"{\"position\":\"\"}", ARGS_FAILED, labour_position, NULL},
        {"{\"position\":[]}", ARGS_FAILED, labour_position, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_position}, &shift_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
    table = (kit_table){KIT_REF, {.ref = argpick_position}, &labour_field, NULL, labour, 3};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_brand_takes_any_text_as_a_name(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"brand\":\"Club\"}", ARGS_GIVEN, "", "name=Club"},
        {"{\"brand\":\"\"}", ARGS_GIVEN, "", "name="},
        {"{\"brand\":3}", ARGS_FAILED, "brand must be a string", NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_brand}, &brand_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_series_reads_a_uuid_as_an_id_and_else_a_name(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"series_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}", ARGS_GIVEN, "", "id=6f1c2d3e4a5b4c6d8e7f0a1b2c3d4e5f"},
        {"{\"series_id\":\"6F1C2D3E-4A5B-4C6D-8E7F-0A1B2C3D4E5F\"}", ARGS_GIVEN, "", "id=6f1c2d3e4a5b4c6d8e7f0a1b2c3d4e5f"},
        {"{\"series_id\":\"00000000-0000-0000-0000-000000000000\"}", ARGS_GIVEN, "", "id=00000000000000000000000000000000"},
        {"{\"series_id\":\"6f1c2d3e4a5b4c6d8e7f0a1b2c3d4e5f\"}", ARGS_GIVEN, "", "name=6f1c2d3e4a5b4c6d8e7f0a1b2c3d4e5f"},
        {"{\"series_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5g\"}", ARGS_GIVEN, "",
         "name=6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5g"},
        {"{\"series_id\":\"6f1c2d3e-4a5b-4c6d-8e7f_0a1b2c3d4e5f\"}", ARGS_GIVEN, "",
         "name=6f1c2d3e-4a5b-4c6d-8e7f_0a1b2c3d4e5f"},
        {"{\"series_id\":\"Friday Club\"}", ARGS_GIVEN, "", "name=Friday Club"},
        {"{\"series_id\":\"\"}", ARGS_GIVEN, "", "name="},
        {"{\"series_id\":17}", ARGS_FAILED, "series_id must be a string", NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_series}, &series_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

CTEST_SUITE("argpick_names",
            {"category_keeps_the_name_and_reads_a_key_or_an_id", t_category_keeps_the_name_and_reads_a_key_or_an_id},
            {"category_reads_no_number_from_other_texts", t_category_reads_no_number_from_other_texts},
            {"position_takes_a_nonempty_text_as_a_name", t_position_takes_a_nonempty_text_as_a_name},
            {"brand_takes_any_text_as_a_name", t_brand_takes_any_text_as_a_name},
            {"series_reads_a_uuid_as_an_id_and_else_a_name", t_series_reads_a_uuid_as_an_id_and_else_a_name})
