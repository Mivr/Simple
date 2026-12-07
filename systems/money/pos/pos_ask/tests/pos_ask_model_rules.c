#include <string.h>

#include "systems/money/pos/pos_ask/tests/pos_ask_model.h"

static const char *const unknown_texts[POS_TOOLS] = {
    "unknown argument; the arguments are category, search, include_retired and offset",
    "unknown argument; this tool takes no arguments",
    "unknown argument; the arguments are name, category, price_eur, price_cents, tax_group and unit",
    "unknown argument; the arguments are product_id, name, category, price_eur and price_cents",
    "unknown argument; the arguments are product_id",
    "unknown argument; the arguments are product_id",
    "unknown argument; the arguments are product_id and offset",
    "unknown argument; the arguments are name and order",
    "unknown argument; the arguments are category, name and order",
    "unknown argument; the arguments are category"};

const char *model_unknown_text(uint16_t tool) {
    return tool < POS_TOOLS ? unknown_texts[tool] : "";
}

static bool blank(char symbol) {
    return symbol == ' ' || (symbol >= '\t' && symbol <= '\r');
}

static void trimmed(const char *text, const char **start, size_t *length) {
    size_t first = 0;
    size_t last = strlen(text);
    while (first < last && blank(text[first])) first++;
    while (last > first && blank(text[last - 1u])) last--;
    *start = text + first;
    *length = last - first;
}

bool pos_ask_model_name_of(const model_pick *pick, const char **text, size_t *length) {
    if (pick->shape != MODEL_TEXT) return false;
    trimmed(pick->text, text, length);
    if (*length == 0u || *length > 56u) return false;
    for (size_t index = 0; index < *length; index++) {
        unsigned char byte = (unsigned char)(*text)[index];
        if (byte < 0x20u || byte == 0x7Fu) return false;
    }
    return true;
}

bool model_search_of(const model_pick *pick, const char **text, size_t *length) {
    if (pick->shape != MODEL_TEXT) return false;
    trimmed(pick->text, text, length);
    return *length >= 1u && *length <= 56u;
}

static bool decimal(const char *text, uint64_t *value) {
    size_t length = strlen(text);
    uint64_t total = 0;
    if (length == 0u || length > 10u) return false;
    for (size_t index = 0; index < length; index++) {
        if (text[index] < '0' || text[index] > '9') return false;
        total = total * 10u + (uint64_t)(text[index] - '0');
    }
    *value = total;
    return total <= UINT32_MAX;
}

static uint32_t by_key(const items_menu *menu, const char *digits) {
    uint64_t key = 0;
    if (strlen(digits) > 1u && digits[0] == '0') return 0;
    if (!decimal(digits, &key)) return 0;
    return items_category_of_key(menu, (uint32_t)key);
}

static uint32_t by_number(const items_menu *menu, const char *digits) {
    items_group_info info;
    uint64_t number = 0;
    if (!decimal(digits, &number) || number == 0u || number >= POS_GROUP_LOCAL) return 0;
    return items_group_describe(menu, (uint32_t)number, &info) ? (uint32_t)number : 0u;
}

uint32_t model_category(const items_menu *menu, const char *text) {
    uint32_t group = items_group_by_name(menu, (core_str_t){text, strlen(text)});
    if (group != 0u) return group;
    if (strncmp(text, "new-", 4) == 0) return by_key(menu, text + 4);
    return by_number(menu, text);
}

uint32_t model_product(const items_menu *menu, uint64_t number) {
    items_view shown;
    uint32_t key = 0;
    if (number > UINT32_MAX) key = (uint32_t)(number & UINT32_MAX);
    if (number <= UINT32_MAX) key = items_key_of_pos_id(menu, (uint32_t)number);
    if (key == 0u || !items_item_view(menu, key, &shown)) return 0;
    return key;
}

model_removal pos_ask_model_remove(const items_menu *menu, uint32_t group) {
    items_category_info info;
    model_removal removal = {.reason = 0, .group = group};
    if (!items_category_describe(menu, group, &info)) return removal;
    if ((info.flags & POS_CATEGORY_FLAG_GONE) != 0u) {
        removal.reason = POS_REMOVE_GONE;
    } else if ((info.flags & POS_CATEGORY_FLAG_LOCAL) != 0u) {
        bool failed = info.change != 0u && info.kind == POS_CHANGE_ADD && info.state == POS_STATE_FAILED;
        removal.reason = failed ? 0u : POS_REMOVE_WAITING_ADD;
    } else {
        removal.reason = info.empty ? POS_REMOVE_EMPTY : POS_REMOVE_HOLDING;
    }
    return removal;
}
