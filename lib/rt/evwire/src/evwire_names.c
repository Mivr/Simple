#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evwire/src/evwire_internal.h"

size_t evwire_name_bytes(const char *name) {
    const char *end = name == NULL ? NULL : memchr(name, '\0', EV_MAX_NAME_BYTES + 1u);
    if (name == NULL) return 0;
    return end == NULL ? EV_MAX_NAME_BYTES + 1u : (size_t)(end - name);
}

static bool word_start(char letter) {
    return letter >= 'a' && letter <= 'z';
}

static bool word_rest(char letter) {
    return word_start(letter) || (letter >= '0' && letter <= '9') || letter == '_';
}

static bool letter_fits(const char *name, size_t offset) {
    if (offset == 0 || name[offset - 1] == '.') return word_start(name[offset]);
    return name[offset] == '.' || word_rest(name[offset]);
}

uint32_t evwire_name_words(const char *name) {
    size_t bytes = evwire_name_bytes(name);
    uint32_t words = 1;
    if (bytes == 0 || bytes > EV_MAX_NAME_BYTES || name[bytes - 1] == '.') return 0;
    for (size_t offset = 0; offset < bytes; offset++) {
        if (!letter_fits(name, offset)) return 0;
        if (name[offset] == '.') words++;
    }
    return words;
}

static size_t first_word_bytes(const char *name) {
    size_t bytes = 0;
    if (name == NULL) return 0;
    while (bytes <= EV_MAX_NAME_BYTES && name[bytes] != '\0' && name[bytes] != '.') bytes++;
    return bytes;
}

bool evwire_same_name(const char *left, const char *right) {
    size_t bytes;
    if (left == NULL || right == NULL || left[0] != right[0]) return false;
    bytes = evwire_name_bytes(left);
    return bytes <= EV_MAX_NAME_BYTES && bytes == evwire_name_bytes(right) && memcmp(left, right, bytes) == 0;
}

bool evwire_prefix_is(const char *name, const char *word) {
    size_t bytes = first_word_bytes(name);
    if (word == NULL || bytes == 0 || bytes > EV_MAX_NAME_BYTES || bytes != evwire_name_bytes(word)) return false;
    return memcmp(name, word, bytes) == 0;
}

bool evwire_same_prefix(const char *left, const char *right) {
    size_t bytes = first_word_bytes(left);
    if (right == NULL || bytes == 0 || bytes > EV_MAX_NAME_BYTES || bytes != first_word_bytes(right)) return false;
    return memcmp(left, right, bytes) == 0;
}

bool evwire_second_word_is(const char *name, const char *word) {
    size_t first = first_word_bytes(name);
    if (evwire_name_words(name) != 2) return false;
    return evwire_same_name(name + first + 1, word);
}

static evwire_finding misnamed(evwire_walk *walk, uint16_t other) {
    return evwire_fail(walk, EVWIRE_NAME, EVWIRE_NONE, other);
}

static evwire_finding system_name(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    if (evwire_name_words(walk->system_decl->name) == 1) return EVWIRE_OK;
    return misnamed(walk, EVWIRE_NONE);
}

static bool library_named(const ev_catalog *catalog, const char *name) {
    if (catalog->libraries == NULL || catalog->library_count > EV_MAX_LIBRARIES) return false;
    for (uint16_t library = 0; library < catalog->library_count; library++) {
        const ev_catalog *listed = catalog->libraries[library];
        if (listed != NULL && evwire_prefix_is(name, listed->name)) return true;
    }
    return false;
}

static uint16_t library_lister(const ev_system *system, const char *name) {
    for (uint16_t subsystem = 0; subsystem < system->subsystem_count; subsystem++) {
        if (library_named(system->subsystems[subsystem].catalog, name)) return subsystem;
    }
    return EVWIRE_NONE;
}

static evwire_finding subsystem_name(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_subsystem *subsystem = walk->subsystem_decl;
    const char *catalog_name = subsystem->catalog->name;
    uint16_t lister;
    if (evwire_name_words(subsystem->name) != 1) return misnamed(walk, EVWIRE_NONE);
    if (evwire_name_words(catalog_name) == 2 && !evwire_second_word_is(catalog_name, subsystem->name)) {
        return misnamed(walk, EVWIRE_NONE);
    }
    lister = library_lister(walk->system_decl, subsystem->name);
    if (lister != EVWIRE_NONE) return misnamed(walk, lister);
    return EVWIRE_OK;
}

static bool module_prefix_holds(const evwire_walk *walk, const char *name) {
    if (walk->subsystem_decl == NULL) return evwire_prefix_is(name, walk->system_decl->name);
    if (evwire_prefix_is(name, walk->subsystem_decl->name)) return true;
    return library_named(walk->subsystem_decl->catalog, name);
}

static evwire_finding instance_names(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_module *module = walk->module;
    if (evwire_name_words(module->name) < 2 || !module_prefix_holds(walk, module->name)) {
        return misnamed(walk, EVWIRE_NONE);
    }
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        const char *name = module->selectors[selector].name;
        if (evwire_name_words(name) < 2 || !evwire_same_prefix(name, module->name)) return misnamed(walk, selector);
    }
    return EVWIRE_OK;
}

evwire_finding evwire_find_name(evwire_walk *walk) {
    evwire_finding finding = evwire_each_system(walk, system_name);
    if (finding == EVWIRE_OK) finding = evwire_each_subsystem(walk, subsystem_name);
    if (finding == EVWIRE_OK) finding = evwire_each_instance(walk, instance_names);
    return finding;
}
