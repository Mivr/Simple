#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"

static char wanted[1024];
static char scene_name[16];

static bool stored_item(const char *name) {
    pos_item_set item = {.key = 1, .pos_id = 17, .price_cents = 650, .tax_group = VP_TAX, .unit = VP_UNIT, .n_groups = 1};
    pos_item_named named = {.key = 1};
    pos_group group = {.group = VP_COCKTAILS};
    item.groups[0] = VP_COCKTAILS;
    vp_copy(item.inv, sizeof item.inv, name);
    vp_copy(named.name, sizeof named.name, name);
    vp_copy(group.name, sizeof group.name, name);
    return vp_fold(POS_GROUP_SET, &group, sizeof group) && vp_fold(POS_ITEM_SET, &item, sizeof item) &&
           vp_fold(POS_ITEM_NAMED, &named, sizeof named);
}

static bool scene_of(const char *name) {
    vp_change_spec spec = {.change = 1, .rev = 1, .key = 1, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL, .price_cents = 650,
                           .group = VP_COCKTAILS, .name = name};
    return vp_reset() && stored_item(name) && vp_change(&spec) && vp_failed(1, 1, name);
}

static void name_of(unsigned byte, bool masked) {
    unsigned shown = masked && (byte < 0x20u || byte == 0x7Fu) ? 0x20u : byte;
    scene_name[0] = 'a';
    scene_name[1] = 'b';
    scene_name[2] = (char)shown;
    scene_name[3] = 'c';
    scene_name[4] = 'd';
    scene_name[5] = '\0';
}

static const char *wanted_for(const char *shown) {
    (void)snprintf(wanted, sizeof wanted,
                   "17: last change failed: %s\nRequested: add with name \"%s\", category %s, price 6.50 EUR, tax group 2, unit 1, "
                   "inventory number %s.\n17 | %s | 6.50 EUR | %s | on sale | last change failed: %s",
                   shown, shown, shown, shown, shown, shown, shown);
    return wanted;
}

static bool shown_as_postool_wrote_it(unsigned byte) {
    char given[16];
    pos_answered_products answered = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    name_of(byte, false);
    (void)strcpy(given, scene_name);
    answered.key = 1;
    name_of(byte, true);
    return scene_of(given) && vp_says(&answered, "", wanted_for(scene_name));
}

static void t_user_texts_are_written_as_postool_wrote_them(ctest_t *test) {
    for (unsigned byte = 1; byte < 256u; byte++) CHECK(test, shown_as_postool_wrote_it(byte));
}

static void t_a_zero_byte_ends_a_stored_name(ctest_t *test) {
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    pos_item_named named = {.key = 1};
    CHECK(test, vp_reset() && vp_group(VP_COCKTAILS, "Cocktails") && vp_item(17, 650, VP_COCKTAILS, "Gin"));
    memcpy(named.name, "ab\0cd", 5);
    CHECK(test, vp_fold(POS_ITEM_NAMED, &named, sizeof named));
    CHECK(test, vp_says(&answered, "", "1 product.\n17 | ab | 6.50 EUR | Cocktails | on sale | on the POS"));
}

static bool argument_text_is_as_it_is(unsigned byte) {
    pos_answered_products answered = vp_answered(POS_TOOL_UPDATE_PRODUCT, POS_OUTCOME_BAD_ARGUMENTS);
    unsigned char tail[5] = {'a', 'b', (unsigned char)byte, 'c', 'd'};
    char expected[6] = {'a', 'b', (char)byte, 'c', 'd', '\0'};
    core_str_t shown;
    bool is_error = false;
    if (byte == 0u) return true;
    if (vp_deliver(&answered, tail, sizeof tail) != EVTEST_OK || !vp_rendered(&shown, &is_error)) return false;
    return is_error && shown.len == 5u && memcmp(shown.ptr, expected, 5) == 0;
}

static void t_an_argument_error_text_is_written_as_it_is(ctest_t *test) {
    CHECK(test, vp_reset());
    for (unsigned byte = 0; byte < 256u; byte++) CHECK(test, argument_text_is_as_it_is(byte));
}

static void t_a_line_feed_inside_a_name_is_shown_as_a_space(ctest_t *test) {
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    CHECK(test, vp_reset() && vp_group(VP_COCKTAILS, "Cocktails") && vp_item(17, 650, VP_COCKTAILS, "Gin\ntonic\r\tXL"));
    CHECK(test, vp_says(&answered, "", "1 product.\n17 | Gin tonic  XL | 6.50 EUR | Cocktails | on sale | on the POS"));
}

CTEST_SUITE("view_products_text",
            {"user_texts_are_written_as_postool_wrote_them", t_user_texts_are_written_as_postool_wrote_them},
            {"a_zero_byte_ends_a_stored_name", t_a_zero_byte_ends_a_stored_name},
            {"an_argument_error_text_is_written_as_it_is", t_an_argument_error_text_is_written_as_it_is},
            {"a_line_feed_inside_a_name_is_shown_as_a_space", t_a_line_feed_inside_a_name_is_shown_as_a_space})
