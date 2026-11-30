#include <string.h>

#include "systems/club/icash/joint/tests/icjoint.h"

enum { FIRST_CATEGORY_ITEM = 3001, FIRST_NEW_ITEM = 4001, NAMED_GROUPS = IJ_CATEGORIES - IJ_EMPTY_CATEGORIES };

static const char *const k_category_names[IJ_CATEGORIES] = {
    "Луна",       "Север", "Kestrel Mix", "Тиха вода", "Orchid Fizz", "Мост",  "Pebble Bar", "Звезда", "Lantern", "Фар",
    "Copper Cup", "Пясък", "Harbor Tea",  "Вятър",     "Maple Row",   "Искра", "Quartz",     "Облак",  "Tidal",   "Кедър"};

static void name_item(ij_item_t *item, const char *group_name, uint32_t index) {
    core_buf_t text;
    (void)core_buf_init(&text, item->name, sizeof item->name - 1);
    core_buf_put_str(&text, core_str_from_cstr(group_name));
    core_buf_put_char(&text, ' ');
    core_buf_put_u64(&text, index);
    (void)core_buf_init(&text, item->inv, sizeof item->inv - 1);
    core_buf_put_str(&text, core_str_from_cstr("CAT-"));
    core_buf_put_u64(&text, 100 + index);
}

static void seed_category_item(uint32_t index) {
    ij_item_t *item = &ij_pos.items[ij_pos.n_items++];
    memset(item, 0, sizeof *item);
    item->ident = FIRST_CATEGORY_ITEM + index;
    item->groups[0] = index % NAMED_GROUPS + 1;
    item->n_groups = 1;
    item->price_cents = (int32_t)(300 + (index * 45) % 1200);
    item->tax_group = index % 2 + 1;
    item->unit = 1;
    item->forbid = index % 11 == 4;
    name_item(item, k_category_names[item->groups[0] - 1u], index);
}

void ij_seed_categories(void) {
    ij_pos.next_group_id = 1;
    for (uint32_t index = 0; index < IJ_CATEGORIES; index++) {
        (void)ij_group_new(k_category_names[index], (int32_t)((index * 7) % 23 + 2));
    }
    for (uint32_t index = 0; index < IJ_ITEMS; index++) seed_category_item(index);
    ij_pos.next_item_id = FIRST_NEW_ITEM;
}

static bool same_text(core_str_t text, const char *expected) { return core_str_eq(text, core_str_from_cstr(expected)); }

static bool live_category_matches(const ij_group_t *group, const pos_category_info_t *info) {
    bool extras = group->comment[0] != '\0' || group->stand != 0;
    if ((info->flags & POS_CATEGORY_FLAG_LISTED) == 0 || (info->flags & POS_CATEGORY_FLAG_GONE) != 0) return false;
    if (((info->flags & POS_CATEGORY_FLAG_EXTRAS) != 0) != extras) return false;
    if (!info->order_known || info->order != group->order || info->stand != group->stand) return false;
    if (info->sync != POS_SYNC_ON_POS && info->sync != POS_SYNC_FAILED) return false;
    return same_text(info->name, group->name);
}

static bool group_matches(const ij_group_t *group) {
    pos_category_info_t info;
    bool known = pos_category(ij_catalog(), group->ident, &info);
    if (group->removed) return !known || (info.flags & POS_CATEGORY_FLAG_GONE) != 0;
    return known && live_category_matches(group, &info);
}

static bool category_on_pos(uint32_t ref) {
    pos_category_info_t info;
    const ij_group_t *group;
    if (!pos_category(ij_catalog(), ref, &info)) return false;
    if ((info.flags & POS_CATEGORY_FLAG_GONE) != 0) return true;
    group = pos_group_is_local(ref) ? NULL : ij_group_of(ref);
    return group != NULL && !group->removed;
}

size_t ij_category_mismatches(void) {
    uint32_t refs[POS_GROUPS_CAP];
    size_t wrong = 0, listed = pos_group_list(ij_catalog(), refs, POS_GROUPS_CAP);
    for (size_t index = 0; index < ij_pos.n_groups; index++) wrong += group_matches(&ij_pos.groups[index]) ? 0u : 1u;
    for (size_t index = 0; index < listed; index++) wrong += category_on_pos(refs[index]) ? 0u : 1u;
    return wrong;
}
