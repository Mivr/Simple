#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum {
    HOUR_S = 3600,
    NIGHT_ROWS = 59,
    SLOT_S = 300,
    FIRST_ITEM_INDEX_GROUPS = 9,
    BAR_ONE = 21,
    BAR_TWO = 22,
    CARD_OTHER_TYPE = 4,
    TIP_BASE = 150,
    FIVE_DIGITS = 100000,
    FIRST_NEW_ITEM = 2001
};

static const char *const k_group_names[IJ_GROUPS] = {"Бира", "Вино",  "Коктейли", "Безалкохолни",
                                                     "Кафе", "Храна", "Вход",     "Цигари"};

static void put_digits(core_buf_t *out, uint64_t value, size_t width) {
    char digits[24];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0 && count < sizeof digits);
    while (count < width && count < sizeof digits) digits[count++] = '0';
    while (count > 0) core_buf_put_char(out, digits[--count]);
}

void ij_money_text(int64_t value, size_t decimals, char *out, size_t cap) {
    core_buf_t text;
    uint64_t magnitude = value < 0 ? (uint64_t)(-value) : (uint64_t)value, scale = 1;
    for (size_t index = 0; index < decimals; index++) scale *= 10;
    (void)core_buf_init(&text, out, cap - 1);
    if (value < 0) core_buf_put_char(&text, '-');
    put_digits(&text, magnitude / scale, 1);
    core_buf_put_char(&text, '.');
    put_digits(&text, magnitude % scale, decimals);
    out[text.len] = '\0';
}

size_t ij_local_text(int64_t utc, char out[IJ_LOCAL_TEXT + 1]) {
    core_buf_t text;
    int64_t local = utc + eutime_offset_s(utc, CLUB_UTC_OFFSET_S), of_day = local % IJ_DAY_S;
    (void)core_buf_init(&text, out, IJ_LOCAL_TEXT + 1);
    text.len = eutime_day_to_text((int32_t)(local / IJ_DAY_S), out, IJ_LOCAL_TEXT + 1);
    core_buf_put_char(&text, ' ');
    put_digits(&text, (uint64_t)(of_day / HOUR_S), 2);
    core_buf_put_char(&text, ':');
    put_digits(&text, (uint64_t)(of_day / 60 % 60), 2);
    core_buf_put_char(&text, ':');
    put_digits(&text, (uint64_t)(of_day % 60), 2);
    out[text.len] = '\0';
    return text.len;
}

static void numbered(char *out, size_t cap, const char *head, uint64_t number, size_t width) {
    core_buf_t text;
    (void)core_buf_init(&text, out, cap - 1);
    core_buf_put_str(&text, core_str_from_cstr(head));
    put_digits(&text, number, width);
    out[text.len] = '\0';
}

static void seed_groups(void) {
    for (uint32_t index = 0; index < IJ_GROUPS; index++) {
        ij_group_t *group = &ij_pos.groups[ij_pos.n_groups++];
        group->ident = index + 1;
        memcpy(group->name, k_group_names[index], strlen(k_group_names[index]));
    }
}

static void seed_item(uint32_t index) {
    ij_item_t *item = &ij_pos.items[ij_pos.n_items++];
    item->ident = IJ_FIRST_ITEM + index;
    item->groups[0] = index % IJ_GROUPS + 1;
    item->n_groups = 1;
    if (index == FIRST_ITEM_INDEX_GROUPS) {
        item->groups[0] = 2;
        item->groups[1] = 3;
        item->n_groups = 2;
    }
    item->price_cents = (int32_t)(250 + (index * 35) % 1500);
    item->tax_group = index % 2 + 1;
    item->unit = 1;
    item->forbid = index % 10 == 7;
    item->deleted = index == IJ_ITEMS - 1;
    numbered(item->inv, sizeof item->inv, "INV-", index, 4);
    numbered(item->name, sizeof item->name, k_group_names[item->groups[0] - 1], index, 3);
    if (index == 0) {
        memcpy(item->inv, "TIP-1", sizeof "TIP-1");
        memcpy(item->name, "Бакшиш", sizeof "Бакшиш");
    }
}

static int64_t night_time(uint32_t position, int32_t day) {
    int64_t second = 21 * HOUR_S + (int64_t)position * SLOT_S;
    return eutime_local_to_utc(day, (int32_t)second, CLUB_UTC_OFFSET_S);
}

static uint32_t register_of(uint32_t index) {
    static const uint32_t registers[4] = {IJ_DOOR_REGISTER, BAR_ONE, BAR_TWO, BAR_ONE};
    return index == 7 ? IJ_OTHER_REGISTER : registers[index % 4];
}

static void add_pay(ij_receipt_t *receipt, uint32_t type, int32_t cents) {
    receipt->pays[receipt->n_pays].pay_type = type;
    receipt->pays[receipt->n_pays].cents = receipt->refund ? -cents : cents;
    receipt->n_pays++;
}

static void add_line(ij_receipt_t *receipt, const char *inv, int64_t cents, bool deleted) {
    ij_line_t *line = &receipt->lines[receipt->n_lines++];
    memcpy(line->inv, inv, strlen(inv));
    line->quantity5 = receipt->refund ? -FIVE_DIGITS : FIVE_DIGITS;
    line->price5 = cents * 1000;
    line->deleted = deleted;
}

static void seed_money(ij_receipt_t *receipt, uint32_t index) {
    int32_t base = (int32_t)(500 + (index * 137) % 4000);
    int32_t tip = index % 5 == 2 ? (int32_t)(TIP_BASE + (index % 3) * 50) : 0;
    int32_t total = base + tip;
    add_line(receipt, "INV-0002", base, false);
    if (tip > 0) add_line(receipt, "TIP-1", tip, false);
    if (index == 12) add_line(receipt, "TIP-1", 999, true);
    if (index % 3 == 0) add_pay(receipt, IJ_CASH_TYPE, total);
    if (index % 3 == 1) add_pay(receipt, index % 6 == 4 ? CARD_OTHER_TYPE : IJ_CARD_TYPE, total);
    if (index % 3 == 2 && total > 1000) {
        add_pay(receipt, IJ_CASH_TYPE, 1000);
        add_pay(receipt, IJ_CARD_TYPE, total - 1000);
    } else if (index % 3 == 2) {
        add_pay(receipt, IJ_CASH_TYPE, total);
    }
}

static void seed_receipt(uint32_t index) {
    ij_receipt_t *receipt = &ij_pos.receipts[ij_pos.n_receipts++];
    bool second = index >= NIGHT_ROWS;
    int32_t day = IJ_FIRST_DAY + (second ? 1 : 0);
    receipt->ident = IJ_FIRST_RECEIPT + index;
    receipt->refund = index % 13 == 5;
    receipt->register_id = register_of(index);
    receipt->complete_utc = night_time(second ? index - NIGHT_ROWS : index, day);
    receipt->create_utc = receipt->complete_utc - 20 * 60;
    seed_money(receipt, index);
    if (receipt->ident == IJ_VOID_RECEIPT || receipt->ident == IJ_OPEN_RECEIPT) {
        receipt->status = receipt->ident == IJ_VOID_RECEIPT ? IJ_OP_DELETED : IJ_OP_OPEN;
        receipt->create_utc = night_time(receipt->ident == IJ_VOID_RECEIPT ? 24 : 30, day);
        receipt->complete_utc = 0;
    }
}

void ij_seed(void) {
    seed_groups();
    for (uint32_t index = 0; index < IJ_ITEMS; index++) seed_item(index);
    for (uint32_t index = 0; index < IJ_RECEIPTS; index++) seed_receipt(index);
    ij_pos.next_item_id = FIRST_NEW_ITEM;
}

ij_item_t *ij_item_of(uint32_t ident) {
    for (size_t index = 0; index < ij_pos.n_items; index++) {
        if (ij_pos.items[index].ident == ident) return &ij_pos.items[index];
    }
    return NULL;
}

ij_receipt_t *ij_receipt_of(uint32_t ident) {
    for (size_t index = 0; index < ij_pos.n_receipts; index++) {
        if (ij_pos.receipts[index].ident == ident) return &ij_pos.receipts[index];
    }
    return NULL;
}

const char *ij_group_name(uint32_t group) {
    for (size_t index = 0; index < ij_pos.n_groups; index++) {
        if (ij_pos.groups[index].ident == group) return ij_pos.groups[index].name;
    }
    return NULL;
}
