#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/src/evcat_internal.h"

static const char FOREIGN_WORD[] = "foreign";

static evcat_form scope_form(uint16_t scope) {
    if (scope == EV_SCOPE_RUNTIME) return EVCAT_FORM_RUNTIME;
    if (scope >= EV_SCOPE_FIRST_SUBSYSTEM && scope <= EV_SCOPE_LAST_SUBSYSTEM) return EVCAT_FORM_SUBSYSTEM;
    if (scope == EV_SCOPE_FOREIGN) return EVCAT_FORM_FOREIGN;
    if (scope == EV_SCOPE_LIBRARY) return EVCAT_FORM_LIBRARY;
    return EVCAT_FORM_ALONE;
}

static evcat_rc catalog_arg(const ev_catalog *catalog) {
    if (catalog == NULL) return EVCAT_ARG;
    if (catalog->entries == NULL && catalog->entry_count > 0) return EVCAT_ARG;
    if (catalog->libraries == NULL && catalog->library_count > 0) return EVCAT_ARG;
    return EVCAT_OK;
}

static evcat_rc catalog_scope(const ev_catalog *catalog, evcat_place *place) {
    place->form = scope_form(catalog->scope);
    if (place->form == EVCAT_FORM_ALONE) return EVCAT_SCOPE;
    if (place->form == EVCAT_FORM_RUNTIME && !evcat_same_name(catalog->name, "rt")) return EVCAT_SCOPE;
    return EVCAT_OK;
}

static void second_word(const char *name, evcat_place *place) {
    size_t first = evcat_first_word_bytes(name);
    place->prefix = name + first + 1;
    place->prefix_bytes = evcat_name_bytes(name) - first - 1;
}

static bool catalog_name_holds(const ev_catalog *catalog, evcat_place *place) {
    uint32_t words = evcat_name_words(catalog->name);
    place->prefix = catalog->name;
    place->prefix_bytes = evcat_first_word_bytes(catalog->name);
    if (place->form == EVCAT_FORM_RUNTIME) return true;
    if (place->form == EVCAT_FORM_LIBRARY) return words == 1;
    if (words != 2) return false;
    second_word(catalog->name, place);
    return place->form == EVCAT_FORM_SUBSYSTEM || evcat_same_name(place->prefix, FOREIGN_WORD);
}

static evcat_rc catalog_frame(const ev_catalog *catalog, evcat_place *place) {
    evcat_rc result = catalog_arg(catalog);
    if (result == EVCAT_OK) result = catalog_scope(catalog, place);
    if (result == EVCAT_OK && !catalog_name_holds(catalog, place)) result = EVCAT_CATALOG_NAME;
    if (result != EVCAT_OK) return result;
    place->catalog = catalog;
    if (catalog->entry_count == 0 || catalog->entry_count > EV_MAX_ENTRIES) return EVCAT_TOO_MANY;
    if (catalog->library_count > EV_MAX_LIBRARIES) return EVCAT_TOO_MANY;
    return EVCAT_OK;
}

static evcat_rc catalog_entries(const ev_catalog *catalog, evcat_place *place, evcat_report *report) {
    for (uint16_t index = 0; index < catalog->entry_count; index++) {
        place->index = index;
        evcat_rc verdict = evcat_entry_rules(catalog->entries[index], place, report);
        if (verdict != EVCAT_OK) return verdict;
    }
    return EVCAT_OK;
}

static bool library_holds(const ev_catalog *library) {
    evcat_place place = {.catalog = NULL, .prefix = NULL, .prefix_bytes = 0, .form = EVCAT_FORM_ALONE, .index = 0};
    evcat_report ignored;
    if (catalog_frame(library, &place) != EVCAT_OK) return false;
    if (place.form != EVCAT_FORM_LIBRARY || library->library_count != 0) return false;
    return catalog_entries(library, &place, &ignored) == EVCAT_OK;
}

static evcat_rc listed_libraries(const ev_catalog *catalog, evcat_form form) {
    if (form != EVCAT_FORM_SUBSYSTEM) return catalog->library_count == 0 ? EVCAT_OK : EVCAT_LIBRARY;
    for (uint16_t index = 0; index < catalog->library_count; index++) {
        if (catalog->libraries[index] == NULL) return EVCAT_ARG;
        if (!library_holds(catalog->libraries[index])) return EVCAT_LIBRARY;
    }
    return EVCAT_OK;
}

static bool listed_by_library(const ev_entry *entry, const ev_catalog *catalog) {
    for (uint16_t library = 0; library < catalog->library_count; library++) {
        const ev_catalog *listed = catalog->libraries[library];
        for (uint16_t index = 0; index < listed->entry_count; index++) {
            if (listed->entries[index] == entry) return true;
        }
    }
    return false;
}

bool evcat_has_prefix(const char *name, const evcat_place *place) {
    size_t first = evcat_first_word_bytes(name);
    return first == place->prefix_bytes && memcmp(name, place->prefix, first) == 0;
}

evcat_rc evcat_library_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)report;
    if (place->form == EVCAT_FORM_LIBRARY && !evcat_has_prefix(entry->name, place)) return EVCAT_LIBRARY;
    if (place->form != EVCAT_FORM_SUBSYSTEM || evcat_has_prefix(entry->name, place)) return EVCAT_OK;
    if (listed_by_library(entry, place->catalog)) return EVCAT_OK;
    return EVCAT_LIBRARY;
}

evcat_rc evcat_check(const ev_catalog *catalog, evcat_report *report) {
    evcat_place place = {.catalog = NULL, .prefix = NULL, .prefix_bytes = 0, .form = EVCAT_FORM_ALONE, .index = 0};
    evcat_report local = {.result = EVCAT_OK, .entry = EVCAT_NO_INDEX, .field = EVCAT_NO_INDEX, .in_tail = false};
    evcat_rc result = catalog_frame(catalog, &place);
    if (result == EVCAT_OK) result = listed_libraries(catalog, place.form);
    if (result == EVCAT_OK) result = catalog_entries(catalog, &place, &local);
    if (result == EVCAT_OK) local.entry = EVCAT_NO_INDEX;
    local.result = result;
    if (report != NULL) *report = local;
    return result;
}

const ev_entry *evcat_entry(const ev_catalog *catalog, uint16_t kind) {
    uint16_t index = kind % EV_SCOPE_KINDS;
    if (catalog == NULL || catalog->entries == NULL) return NULL;
    if (kind / EV_SCOPE_KINDS != catalog->scope || index >= catalog->entry_count) return NULL;
    return catalog->entries[index];
}
