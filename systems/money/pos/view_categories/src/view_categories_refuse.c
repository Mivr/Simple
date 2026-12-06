#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

static uint32_t view_categories_concerned(const pos_answered_categories *answered) {
    return answered->other != 0u ? answered->other : answered->group;
}

static void view_categories_put_category_words(rows *builder, uint32_t group) {
    rows_literal(builder, "category ");
    view_categories_put_category_id(builder, group);
}

static void view_categories_put_duplicate(rows *builder, const view_categories_subject *subject, uint32_t group) {
    view_categories_put_category_words(builder, group);
    rows_literal(builder, " already has that name.\n");
    view_categories_put_group_line(builder, subject->menu, group);
}

static void view_categories_put_locked(rows *builder, uint32_t group) {
    view_categories_put_category_words(builder, group);
    rows_literal(builder, " has settings on the POS that a change sent from here would erase (a remark, a picture, "
                          "accounting codes or a stand); change it in the POS back office.");
}

static void view_categories_put_name_cut(rows *builder, uint32_t group) {
    rows_literal(builder, "the POS name of ");
    view_categories_put_category_words(builder, group);
    rows_literal(builder, " is longer than ");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, POS_NAME_BYTES);
    rows_literal(builder, " bytes and a change sent from here would cut it; give a new name as well, or change it in the "
                          "POS back office.");
}

static void view_categories_put_gone(rows *builder, uint32_t group) {
    view_categories_put_category_words(builder, group);
    rows_literal(builder, " is gone from the POS.");
}

static bool view_categories_put_plain(rows *builder, uint8_t reason) {
    if (reason == POS_REJECT_GROUPS_FULL) {
        rows_literal(builder, "the catalog holds ");
        rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, POS_GROUPS_CAP);
        rows_literal(builder, " categories, the most it can.");
    } else if (reason == POS_REJECT_BAD_NAME) {
        rows_literal(builder, "the name is not valid text.");
    } else if (reason == POS_REJECT_BAD_ORDER) {
        rows_literal(builder, "the order must be a whole number from 0 to ");
        rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, POS_CATEGORY_ORDER_MAX);
        rows_literal(builder, ".");
    } else if (reason == POS_REJECT_UNKNOWN_GROUP) {
        rows_literal(builder, "unknown category.");
    } else {
        return false;
    }
    return true;
}

static bool view_categories_put_subject(rows *builder, const view_categories_subject *subject) {
    uint8_t reason = subject->answered->reason;
    uint32_t group = view_categories_concerned(subject->answered);
    if (reason == POS_REJECT_DUPLICATE_NAME) {
        view_categories_put_duplicate(builder, subject, group);
    } else if (reason == POS_REJECT_CATEGORY_LOCKED) {
        view_categories_put_locked(builder, group);
    } else if (reason == POS_REJECT_CATEGORY_NAME_CUT) {
        view_categories_put_name_cut(builder, group);
    } else if (reason == POS_REJECT_CATEGORY_GONE) {
        view_categories_put_gone(builder, group);
    } else {
        return false;
    }
    return true;
}

void view_categories_put_refusal(rows *builder, const view_categories_subject *subject) {
    uint8_t reason = subject->answered->reason;
    if (view_categories_put_plain(builder, reason) || view_categories_put_subject(builder, subject)) return;
    rows_literal(builder, "the catalog did not accept the request (reason ");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, reason);
    rows_literal(builder, ").");
}
