#include "systems/club/pos/postool/src/postool_internal.h"

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static bool has(const pos_category_info_t *info, unsigned flag) {
    return (info->flags & flag) != 0;
}

void postool_put_category_id(core_buf_t *text, uint32_t group) {
    if (!pos_group_is_local(group)) {
        core_buf_put_u64(text, group);
        return;
    }
    put_words(text, "new-");
    core_buf_put_u64(text, group - POS_GROUP_LOCAL);
}

static void put_name(core_buf_t *text, core_str_t name) {
    if (name.len == 0) put_words(text, "(no name)");
    postool_put_text(text, name);
}

void postool_put_category_label(core_buf_t *text, const pos_category_info_t *info) {
    put_words(text, "category ");
    postool_put_category_id(text, info->group);
    put_words(text, " (");
    put_name(text, info->name);
    core_buf_put_char(text, ')');
}

static void put_counts(core_buf_t *text, const pos_category_info_t *info) {
    core_buf_put_u64(text, info->on_sale);
    put_words(text, " on sale, ");
    core_buf_put_u64(text, info->retired);
    put_words(text, " retired");
    if (info->deleted == 0) return;
    put_words(text, ", ");
    core_buf_put_u64(text, info->deleted);
    put_words(text, " deleted on the POS");
}

static void put_defaults(core_buf_t *text, const pos_category_info_t *info) {
    if (info->tax_group == 0 && info->unit == 0) {
        put_words(text, " | no defaults");
        return;
    }
    put_words(text, " | defaults: tax group ");
    core_buf_put_u64(text, info->tax_group);
    put_words(text, ", unit ");
    core_buf_put_u64(text, info->unit);
}

static void put_order(core_buf_t *text, const pos_category_info_t *info) {
    int64_t order = info->order;
    put_words(text, " | order ");
    if (!info->order_known) {
        core_buf_put_char(text, '-');
        return;
    }
    if (order < 0) core_buf_put_char(text, '-');
    core_buf_put_u64(text, (uint64_t)(order < 0 ? -order : order));
}

static void put_stand(core_buf_t *text, const pos_category_info_t *info) {
    if (!has(info, POS_CATEGORY_FLAG_LISTED) && !has(info, POS_CATEGORY_FLAG_LOCAL)) {
        put_words(text, " | stand -");
        return;
    }
    if (info->stand == 0) {
        put_words(text, " | no stand");
        return;
    }
    put_words(text, " | stand ");
    if (info->stand_name.len == 0) core_buf_put_u64(text, info->stand);
    postool_put_text(text, info->stand_name);
}

static void put_sync(core_buf_t *text, const pos_category_info_t *info) {
    put_words(text, " | ");
    if (info->sync == POS_SYNC_ON_POS) put_words(text, "on the POS");
    if (info->sync == POS_SYNC_WAITING) put_words(text, "change waiting");
    if (info->sync == POS_SYNC_NONE) put_words(text, "-");
    if (info->sync != POS_SYNC_FAILED) return;
    put_words(text, "last change failed: ");
    postool_put_reason(text, info->reason);
}

void postool_put_category_line(core_buf_t *text, const pos_category_info_t *info) {
    postool_put_category_id(text, info->group);
    put_words(text, " | ");
    put_name(text, info->name);
    put_words(text, " | ");
    put_counts(text, info);
    put_defaults(text, info);
    put_order(text, info);
    put_stand(text, info);
    put_sync(text, info);
    if (info->empty) put_words(text, " | empty");
    if ((info->name_flags & POS_FLAG_NAME_CUT) != 0) put_words(text, " | name shortened");
}

void postool_put_group_line(core_buf_t *text, const pos_slice_t *catalog, uint32_t group) {
    pos_category_info_t info;
    if (pos_category(catalog, group, &info)) postool_put_category_line(text, &info);
}
