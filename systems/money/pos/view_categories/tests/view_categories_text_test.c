#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

static char wanted[2048];
static char scene_name[16];

static bool stored_item(const char *name) {
    pos_item_set item = {.key = 1, .pos_id = 17, .price_cents = 650, .tax_group = VC_TAX, .unit = VC_UNIT, .n_groups = 1};
    pos_item_named named = {.key = 1};
    pos_group group = {.group = VC_HOT};
    item.groups[0] = VC_HOT;
    vc_copy(item.inv, sizeof item.inv, name);
    vc_copy(named.name, sizeof named.name, name);
    vc_copy(group.name, sizeof group.name, name);
    return vc_fold(POS_GROUP_SET, &group, sizeof group) && vc_fold(POS_ITEM_SET, &item, sizeof item) &&
           vc_fold(POS_ITEM_NAMED, &named, sizeof named);
}

static bool scene_of(const char *name) {
    vc_category_spec spec = {.change = 1, .rev = 1, .group = VC_HOT, .order = 9, .kind = POS_CHANGE_UPDATE,
                             .mask = POS_CATEGORY_FIELD_ORDER};
    return vc_reset() && stored_item(name) && vc_category_stand(VC_HOT, 3, name) &&
           vc_category_update(&spec) && vc_category_failed(1, name);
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
                   "Refused: the POS does not let this server delete categories; category 7 (%s) still holds 1 product. Move them to "
                   "another category with update_product, then a person can delete it in the POS back office (Стоки, Артикулни "
                   "групи).\n7 | %s | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | stand %s | last change "
                   "failed: %s\n17 | %s | 6.50 EUR | %s | on sale | on the POS",
                   shown, shown, shown, shown, shown, shown);
    return wanted;
}

static bool shown_as_postool_wrote_it(unsigned byte) {
    char given[16];
    pos_answered_categories answered = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_NOT_REMOVABLE);
    name_of(byte, false);
    (void)strcpy(given, scene_name);
    answered.group = VC_HOT;
    answered.reason = POS_REMOVE_HOLDING;
    name_of(byte, true);
    return scene_of(given) && vc_says_error(&answered, "", wanted_for(scene_name));
}

static void t_user_texts_are_written_as_postool_wrote_them(ctest_t *test) {
    for (unsigned byte = 1; byte < 256u; byte++) CHECK(test, shown_as_postool_wrote_it(byte));
}

static void t_a_zero_byte_ends_a_stored_name(ctest_t *test) {
    pos_group named = {.group = VC_HOT};
    CHECK(test, vc_reset());
    memcpy(named.name, "ab\0cd", 5);
    CHECK(test, vc_fold(POS_GROUP_SET, &named, sizeof named));
    CHECK(test, vc_lists_categories("1 category.\n7 | ab | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty"));
}

static bool argument_text_is_as_it_is(unsigned byte) {
    pos_answered_categories answered = vc_answered(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_BAD_ARGUMENTS);
    unsigned char tail[5] = {'a', 'b', (unsigned char)byte, 'c', 'd'};
    char expected[6] = {'a', 'b', (char)byte, 'c', 'd', '\0'};
    core_str_t shown;
    bool is_error = false;
    if (byte == 0u) return true;
    if (vc_deliver(&answered, tail, sizeof tail) != EVTEST_OK || !vc_rendered(&shown, &is_error)) return false;
    return is_error && shown.len == 5u && memcmp(shown.ptr, expected, 5) == 0;
}

static void t_an_argument_error_text_is_written_as_it_is(ctest_t *test) {
    CHECK(test, vc_reset());
    for (unsigned byte = 0; byte < 256u; byte++) CHECK(test, argument_text_is_as_it_is(byte));
}

static void t_a_line_feed_inside_a_name_is_shown_as_a_space(ctest_t *test) {
    CHECK(test, vc_reset() && vc_group(VC_COCKTAILS, "Gin\ntonic\r\tXL"));
    CHECK(test, vc_lists_categories("1 category.\n5 | Gin tonic  XL | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty"));
}

CTEST_SUITE("view_categories_text",
            {"user_texts_are_written_as_postool_wrote_them", t_user_texts_are_written_as_postool_wrote_them},
            {"a_zero_byte_ends_a_stored_name", t_a_zero_byte_ends_a_stored_name},
            {"an_argument_error_text_is_written_as_it_is", t_an_argument_error_text_is_written_as_it_is},
            {"a_line_feed_inside_a_name_is_shown_as_a_space", t_a_line_feed_inside_a_name_is_shown_as_a_space})
