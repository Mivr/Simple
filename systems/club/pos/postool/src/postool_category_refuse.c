#include "systems/club/pos/postool/src/postool_internal.h"

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void put_category(core_buf_t *text, uint32_t group) {
    put_words(text, "category ");
    postool_put_category_id(text, group);
}

static void refuse_duplicate(postool_call_t *call, uint32_t other) {
    put_category(call->text, other);
    put_words(call->text, " already has that name.\n");
    postool_put_group_line(call->text, call->catalog, other);
}

static void refuse_full(core_buf_t *text) {
    put_words(text, "the catalog holds ");
    core_buf_put_u64(text, POS_GROUPS_CAP);
    put_words(text, " categories, the most it can.");
}

static void refuse_locked(core_buf_t *text, uint32_t group) {
    put_category(text, group);
    put_words(text, " has settings on the POS that a change sent from here would erase (a remark, a picture, "
                    "accounting codes or a stand); change it in the POS back office.");
}

static void refuse_name_cut(core_buf_t *text, uint32_t group) {
    put_words(text, "the POS name of ");
    put_category(text, group);
    put_words(text, " is longer than ");
    core_buf_put_u64(text, POS_NAME_BYTES);
    put_words(text, " bytes and a change sent from here would cut it; give a new name as well, or change it in the "
                    "POS back office.");
}

static void refuse_order(core_buf_t *text) {
    put_words(text, "the order must be a whole number from 0 to ");
    core_buf_put_u64(text, POS_CATEGORY_ORDER_MAX);
    core_buf_put_char(text, '.');
}

static void refuse_gone(core_buf_t *text, uint32_t group) {
    put_category(text, group);
    put_words(text, " is gone from the POS.");
}

static void refuse_other(core_buf_t *text, uint8_t reason) {
    put_words(text, "the catalog did not accept the request (reason ");
    core_buf_put_u64(text, reason);
    put_words(text, ").");
}

void postool_refuse_category(postool_call_t *call, const pos_rejected_t *rejected, uint32_t group) {
    core_buf_t *text = call->text;
    uint32_t concerned = rejected->other != 0 ? rejected->other : group;
    uint8_t reason = rejected->reason;
    *call->is_error = true;
    put_words(text, "Refused: ");
    if (reason == POS_REJECT_DUPLICATE_NAME) refuse_duplicate(call, concerned);
    else if (reason == POS_REJECT_GROUPS_FULL) refuse_full(text);
    else if (reason == POS_REJECT_CATEGORY_LOCKED) refuse_locked(text, concerned);
    else if (reason == POS_REJECT_CATEGORY_NAME_CUT) refuse_name_cut(text, concerned);
    else if (reason == POS_REJECT_CATEGORY_GONE) refuse_gone(text, concerned);
    else if (reason == POS_REJECT_BAD_NAME) put_words(text, "the name is not valid text.");
    else if (reason == POS_REJECT_BAD_ORDER) refuse_order(text);
    else if (reason == POS_REJECT_UNKNOWN_GROUP) put_words(text, "unknown category.");
    else refuse_other(text, reason);
}

static size_t keys_waiting_for(postool_call_t *call, uint32_t group) {
    size_t count = pos_changes(call->catalog, call->keys, POS_CHANGES_CAP), index, kept = 0;
    pos_change_info_t change;
    for (index = 0; index < count; index++) {
        if (pos_change_get(call->catalog, call->keys[index], &change) && change.group == group) {
            call->keys[kept++] = change.key;
        }
    }
    return kept;
}

static void put_label(postool_call_t *call, uint32_t group) {
    pos_category_info_t info;
    if (pos_category(call->catalog, group, &info)) {
        postool_put_category_label(call->text, &info);
        return;
    }
    put_category(call->text, group);
}

void postool_refuse_in_use(postool_call_t *call, uint32_t group) {
    size_t count = keys_waiting_for(call, group), stop;
    *call->is_error = true;
    put_words(call->text, "Refused: ");
    postool_put_count(call->text, count, "product waits", "products wait");
    put_words(call->text, " to go into ");
    put_label(call, group);
    put_words(call->text, "; give them another category with update_product, or remove them with remove_product, "
                          "first.");
    stop = postool_put_key_lines(call, call->keys, 0, count);
    if (stop >= count) return;
    core_buf_put_char(call->text, '\n');
    core_buf_put_u64(call->text, count - stop);
    put_words(call->text, " more not shown; get_product_change lists them.");
}
