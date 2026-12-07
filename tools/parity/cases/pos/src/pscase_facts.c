#include "tools/parity/cases/pos/pscase_facts.h"

#include <string.h>

#include "lib/rt/dlog/dlog.h"
#include "systems/club/pos/catalog/catalog.h"
#include "tools/parity/cases/pos/pscase_menu.h"

enum { FIRST_CORR = 900000, MILLISECONDS = 1000, BULK_NAME_BYTES = 50, BULK_FIRST_POS_ID = 5000 };

typedef struct appender {
    dlog_t log;
    uint32_t next_corr;
} appender;

static bool append_event(appender *target, uint16_t type, const void *payload, size_t size) {
    ev_t event;
    if (!ev_put(&event, pos_type(type), payload, size)) {
        return false;
    }
    event.h.seq = dlog_next_seq(&target->log);
    event.h.corr = target->next_corr;
    event.h.mono_ms = (uint64_t)target->next_corr * MILLISECONDS;
    return dlog_append(&target->log, &event) == DLOG_OK;
}

static void put_text(char *room, size_t bytes, const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    memset(room, 0, bytes);
    if (length > bytes) {
        length = bytes;
    }
    if (length > 0) {
        memcpy(room, text, length);
    }
}

static bool append_group(appender *target, const pscase_group_row *row) {
    pos_group_t group;
    pos_category_set_t category;
    bool appended;
    memset(&group, 0, sizeof group);
    memset(&category, 0, sizeof category);
    group.group = row->group;
    put_text(group.name, sizeof group.name, row->name);
    category.group = row->group;
    category.order = row->order;
    category.stand = row->stand;
    category.flags = POS_CATEGORY_FLAG_LISTED;
    put_text(category.stand_name, sizeof category.stand_name, row->stand_name);
    appended = append_event(target, POS_GROUP_SET, &group, sizeof group) &&
               append_event(target, POS_CATEGORY_SET, &category, sizeof category);
    target->next_corr++;
    return appended;
}

static void fill_item(pos_item_set_t *set, pos_item_named_t *named, const pscase_item_row *row) {
    memset(set, 0, sizeof *set);
    memset(named, 0, sizeof *named);
    set->key = row->key;
    set->pos_id = row->pos_id;
    set->price_cents = row->price_cents;
    set->tax_group = row->tax_group;
    set->unit = row->unit;
    memcpy(set->groups, row->groups, sizeof set->groups);
    set->n_groups = row->group_count;
    set->status = row->status;
    set->forbid = row->forbid;
    set->flags = row->flags;
    put_text(set->inv, sizeof set->inv, row->inventory);
    named->key = row->key;
    named->flags = row->name_flags;
    put_text(named->name, sizeof named->name, row->name);
}

static bool append_item(appender *target, const pscase_item_row *row) {
    pos_item_set_t set;
    pos_item_named_t named;
    bool appended;
    fill_item(&set, &named, row);
    appended = append_event(target, POS_ITEM_SET, &set, sizeof set) && append_event(target, POS_ITEM_NAMED, &named, sizeof named);
    target->next_corr++;
    return appended;
}

static bool append_key(appender *target, uint16_t type, uint32_t key) {
    pos_key_t gone;
    bool appended;
    memset(&gone, 0, sizeof gone);
    gone.key = key;
    appended = append_event(target, type, &gone, sizeof gone);
    target->next_corr++;
    return appended;
}

static bool append_category_gone(appender *target, uint32_t group) {
    pos_group_id_t gone;
    bool appended;
    memset(&gone, 0, sizeof gone);
    gone.group = group;
    appended = append_event(target, POS_CATEGORY_GONE, &gone, sizeof gone);
    target->next_corr++;
    return appended;
}

static bool append_failure(appender *target, uint16_t type, uint32_t change, const char *reason) {
    pos_failure_t failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = 1;
    put_text(failure.reason, sizeof failure.reason, reason);
    return append_event(target, type, &failure, sizeof failure);
}

static void fill_change(pos_change_set_t *set, pos_change_named_t *named, const pscase_change_row *row) {
    memset(set, 0, sizeof *set);
    memset(named, 0, sizeof *named);
    set->change = row->change;
    set->rev = 1;
    set->key = row->key;
    set->price_cents = row->price_cents;
    set->group = row->group;
    set->tax_group = row->tax_group;
    set->unit = row->unit;
    set->kind = row->kind;
    set->mask = row->mask;
    set->forbid = row->forbid;
    named->change = row->change;
    put_text(named->name, sizeof named->name, row->name);
}

static bool append_change(appender *target, const pscase_change_row *row) {
    pos_change_set_t set;
    pos_change_named_t named;
    bool appended;
    fill_change(&set, &named, row);
    appended = append_event(target, POS_CHANGE_SET, &set, sizeof set) && append_event(target, POS_CHANGE_NAMED, &named, sizeof named) &&
               (row->failure == NULL || append_failure(target, POS_CHANGE_FAILED, row->change, row->failure));
    target->next_corr++;
    return appended;
}

static bool append_category_change(appender *target, const pscase_category_change_row *row) {
    pos_category_change_set_t set;
    bool appended;
    memset(&set, 0, sizeof set);
    set.change = row->change;
    set.rev = 1;
    set.group = row->group;
    set.order = row->order;
    set.kind = row->kind;
    set.mask = row->mask;
    put_text(set.name, sizeof set.name, row->name);
    appended = append_event(target, POS_CATEGORY_CHANGE_SET, &set, sizeof set) &&
               (row->failure == NULL || append_failure(target, POS_CATEGORY_FAILED, row->change, row->failure));
    target->next_corr++;
    return appended;
}

static bool append_rejected(appender *target, uint8_t reason, uint32_t key) {
    pos_rejected_t rejected;
    bool appended;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = POS_PUT_ITEM;
    rejected.reason = reason;
    rejected.key = key;
    appended = append_event(target, POS_REJECTED, &rejected, sizeof rejected);
    target->next_corr++;
    return appended;
}

static bool append_rows(appender *target) {
    for (size_t index = 0; index < pscase_group_count; index++) {
        if (!append_group(target, &pscase_group_rows[index])) return false;
    }
    for (size_t index = 0; index < pscase_item_count; index++) {
        if (!append_item(target, &pscase_item_rows[index])) return false;
    }
    for (size_t index = 0; index < pscase_gone_item_count; index++) {
        if (!append_key(target, POS_ITEM_GONE, pscase_gone_items[index])) return false;
    }
    for (size_t index = 0; index < pscase_gone_group_count; index++) {
        if (!append_category_gone(target, pscase_gone_groups[index])) return false;
    }
    return true;
}

static bool append_menu(appender *target) {
    if (!append_rows(target)) return false;
    for (size_t index = 0; index < pscase_change_count; index++) {
        if (!append_change(target, &pscase_change_rows[index])) return false;
    }
    for (size_t index = 0; index < pscase_category_change_count; index++) {
        if (!append_category_change(target, &pscase_category_change_rows[index])) return false;
    }
    return append_rejected(target, POS_REJECT_BAD_PRICE, 9) && append_rejected(target, POS_REJECT_UNKNOWN_GROUP, 11);
}

static void put_numbered(char *room, const char *head, uint32_t number, const char *tail) {
    size_t head_length = strlen(head);
    memset(room, 0, POS_NAME_BYTES + 1u);
    memcpy(room, head, head_length);
    room[head_length] = (char)('0' + (number / 100u) % 10u);
    room[head_length + 1u] = (char)('0' + (number / 10u) % 10u);
    room[head_length + 2u] = (char)('0' + number % 10u);
    memcpy(room + head_length + 3u, tail, strlen(tail));
    room[POS_NAME_BYTES] = 0;
}

static bool bulk_item(appender *target, uint32_t number) {
    pscase_item_row row;
    char name[POS_NAME_BYTES + 1];
    memset(&row, 0, sizeof row);
    put_numbered(name, "Product ", number, " with a name long enough to fill the line");
    name[BULK_NAME_BYTES] = 0;
    row.key = number;
    row.pos_id = BULK_FIRST_POS_ID + number;
    row.price_cents = (int32_t)number * 10 + 5;
    row.tax_group = 2;
    row.unit = 1;
    row.groups[0] = 1 + number % PSCASE_BULK_GROUPS;
    row.group_count = 1;
    row.name = name;
    return append_item(target, &row);
}

static bool bulk_change(appender *target, uint32_t number) {
    pscase_change_row row;
    char name[POS_NAME_BYTES + 1];
    memset(&row, 0, sizeof row);
    put_numbered(name, "Renamed product ", number, " of the bulk menu");
    row.change = number;
    row.key = number;
    row.price_cents = (int32_t)number * 10 + 9;
    row.kind = POS_CHANGE_UPDATE;
    row.mask = POS_FIELD_NAME | POS_FIELD_PRICE;
    row.name = name;
    return append_change(target, &row);
}

static bool bulk_group(appender *target, uint32_t number) {
    pscase_group_row row;
    char name[POS_NAME_BYTES + 1];
    put_numbered(name, "Category ", number, " of the bulk menu");
    row.group = number;
    row.order = (int32_t)number * 10;
    row.stand = 2;
    row.name = name;
    row.stand_name = "Main bar";
    return append_group(target, &row);
}

static bool append_bulk(appender *target) {
    for (uint32_t number = 1; number <= PSCASE_BULK_GROUPS; number++) {
        if (!bulk_group(target, number)) return false;
    }
    for (uint32_t number = 1; number <= PSCASE_BULK_ITEMS; number++) {
        if (!bulk_item(target, number)) return false;
    }
    for (uint32_t number = 1; number <= PSCASE_BULK_CHANGES; number++) {
        if (!bulk_change(target, number)) return false;
    }
    return true;
}

static bool keep_all(void *context, const ev_t *event) {
    (void)context;
    (void)event;
    return true;
}

static bool open_log(appender *target, ports_kfs_t files, core_str_t name) {
    static _Alignas(8) unsigned char buffer[DLOG_REC_BYTES * 8];
    uint64_t seen = 0;
    uint64_t torn = 0;
    memset(target, 0, sizeof *target);
    target->next_corr = FIRST_CORR;
    return dlog_open(&target->log, files, name, 1, buffer, sizeof buffer, keep_all, NULL, &seen, &torn) == DLOG_OK && torn == 0;
}

bool pscase_facts_append(ports_kfs_t files, core_str_t name, pscase_facts_kind kind) {
    static appender target;
    if (kind != PSCASE_FACTS_MENU && kind != PSCASE_FACTS_BULK) {
        return false;
    }
    if (!open_log(&target, files, name)) {
        return false;
    }
    return kind == PSCASE_FACTS_MENU ? append_menu(&target) : append_bulk(&target);
}
