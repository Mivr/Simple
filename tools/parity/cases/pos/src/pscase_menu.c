#include "tools/parity/cases/pos/pscase_menu.h"

enum { SALES = 8, NAME_AND_PRICE = 3, NAME_FIELD = 1, ORDER_FIELD = 2 };

const pscase_group_row pscase_group_rows[] = {
    {1, 10, 2, "Beer", "Main bar"},
    {2, 20, 2, "Cocktails", "Main bar"},
    {3, 30, 3, "Soft drinks", "Side bar"},
    {4, 40, 4, "Snacks", "Door"},
    {5, 50, 2, "\320\237\320\270\320\262\320\276", "Main bar"},
    {6, 60, 3, "Wine", "Side bar"},
};

const size_t pscase_group_count = sizeof pscase_group_rows / sizeof pscase_group_rows[0];

const pscase_item_row pscase_item_rows[] = {
    {1, 101, 450, 2, 1, {1}, 1, 0, 0, 0, 0, "ITEM-0001", "Lager half litre"},
    {2, 102, 520, 2, 1, {1}, 1, 0, 0, 0, 0, "ITEM-0002", "Dark lager half litre"},
    {3, 103, 900, 3, 2, {2}, 1, 0, 0, 0, 0, "ITEM-0003", "Mojito"},
    {4, 104, 300, 2, 1, {3}, 1, 0, 0, 0, 0, "ITEM-0004", "Cola"},
    {5, 105, 200, 2, 1, {3}, 1, 0, 0, 0, 0, "ITEM-0005", "Still water"},
    {6, 106, 1100, 3, 2, {2}, 1, 0, 1, 0, 0, "ITEM-0006", "Old special"},
    {7, 107, 480, 2, 1, {1}, 1, 1, 0, 0, 0, "ITEM-0007", "Wheat beer"},
    {8, 108, 350, 2, 1, {3}, 1, 0, 0, 0, 0, "ITEM-0008", "Lemonade"},
    {9, 109, -150, 2, 1, {3}, 1, 0, 0, 0, 0, "ITEM-0009", "Deposit return"},
    {10, 110, 620, 2, 1, {1}, 1, 0, 0, 0, 1, "ITEM-0010", "Imperial stout aged in oak barrels for ten mo"},
    {11, 111, 150, 2, 1, {0}, 0, 0, 0, 0, 0, "ITEM-0011", "Loose item"},
    {12, 112, 700, 3, 2, {1, 3}, 2, 0, 0, 0, 0, "ITEM-0012", "Shandy"},
    {13, 113, 560, 2, 1, {5}, 1, 0, 0, 0, 0, "ITEM-0013", "\320\221\320\270\321\200\320\260 \320\241\320\262\320\265\321\202\320\273\320\260"},
    {14, 114, 1300, 3, 2, {2}, 1, 0, 0, 128, 0, "ITEM-0014", "Negroni"},
    {15, 115, 800, 3, 2, {2}, 1, 0, 0, 0, 0, "ITEM-0015", "Spritz"},
    {16, 116, 250, 2, 1, {3}, 1, 0, 0, 4, 0, "ITEM-0016", "Tonic"},
    {17, 117, 400, 2, 1, {1}, 1, 0, 1, 0, 0, "ITEM-0017", "Old cider"},
};

const size_t pscase_item_count = sizeof pscase_item_rows / sizeof pscase_item_rows[0];

const uint32_t pscase_gone_items[] = {8};
const size_t pscase_gone_item_count = sizeof pscase_gone_items / sizeof pscase_gone_items[0];
const uint32_t pscase_gone_groups[] = {6};
const size_t pscase_gone_group_count = sizeof pscase_gone_groups / sizeof pscase_gone_groups[0];

const pscase_change_row pscase_change_rows[] = {
    {1, 2, 540, 0, 0, 0, 2, NAME_AND_PRICE, 0, "Dark lager 0.5 l", NULL},
    {2, 4, 320, 0, 0, 0, 2, 2, 0, "", "price rejected by the register"},
    {3, 20, 380, 1, 2, 1, 1, 15, 0, "Pale ale half litre", NULL},
    {4, 21, 500, 3, 2, 1, 1, 15, 0, "Ginger beer", ""},
    {5, 6, 0, 0, 0, 0, 2, SALES, 0, "", NULL},
    {6, 22, 300, 0x80000002u, 2, 1, 1, 15, 0, "Brunch juice", NULL},
};

const size_t pscase_change_count = sizeof pscase_change_rows / sizeof pscase_change_rows[0];

const pscase_category_change_row pscase_category_change_rows[] = {
    {1, 2, 25, 2, NAME_FIELD | ORDER_FIELD, "Long drinks", NULL},
    {2, 0x80000001u, 70, 1, NAME_FIELD | ORDER_FIELD, "Seasonal", NULL},
    {3, 0x80000002u, 80, 1, NAME_FIELD | ORDER_FIELD, "Brunch", "name already used on the POS"},
    {4, 4, 45, 2, ORDER_FIELD, "", ""},
    {5, 0x80000003u, 90, 1, NAME_FIELD | ORDER_FIELD, "Dessert", "Group name refused"},
};

const size_t pscase_category_change_count = sizeof pscase_category_change_rows / sizeof pscase_category_change_rows[0];
