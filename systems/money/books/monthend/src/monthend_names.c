#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/monthend/src/monthend_glue.h"

static const char *const item_names[] = {
    NULL,   "statements", "fiscal", "invoices", "bank_matched", "cash", "shifts", "paper_invoices_scanned",
    "undocumented_reviewed", "package_sent",
};

static const char *const class_names[] = {
    "none", "stock", "rent", "utilities", "security", "services", "marketing", "equipment", "fees", "other",
};

_Static_assert(sizeof item_names / sizeof item_names[0] == MONTHEND_ITEMS + 1, "a word for every item");
_Static_assert(sizeof class_names / sizeof class_names[0] == MONTHEND_CLASSES + 1, "a word for every class");

static core_str_t no_name(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

static core_str_t name_at(const char *const *names, size_t count, size_t index) {
    if (index >= count || names[index] == NULL) return no_name();
    return core_str_from_cstr(names[index]);
}

static bool index_of(const char *const *names, size_t count, core_str_t name, uint8_t *index) {
    if (index == NULL || name.ptr == NULL) return false;
    for (size_t position = 0; position < count; position++) {
        if (names[position] != NULL && core_str_eq(name, core_str_from_cstr(names[position]))) {
            *index = (uint8_t)position;
            return true;
        }
    }
    return false;
}

core_str_t monthend_item_name(uint8_t item) {
    return name_at(item_names, sizeof item_names / sizeof item_names[0], item);
}

bool monthend_item_from_name(core_str_t name, uint8_t *item) {
    return index_of(item_names, sizeof item_names / sizeof item_names[0], name, item);
}

core_str_t monthend_class_name(uint8_t class_kind) {
    return name_at(class_names, sizeof class_names / sizeof class_names[0], class_kind);
}

bool monthend_class_from_name(core_str_t name, uint8_t *class_kind) {
    return index_of(class_names, sizeof class_names / sizeof class_names[0], name, class_kind);
}
