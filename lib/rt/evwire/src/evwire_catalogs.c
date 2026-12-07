#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

static evwire_finding catalog_holds(evwire_walk *walk, const ev_catalog *catalog) {
    evcat_report report;
    if (evcat_check(catalog, &report) == EVCAT_OK) return EVWIRE_OK;
    evwire_fail(walk, EVWIRE_CATALOG, EVWIRE_NONE, EVWIRE_NONE);
    walk->report.catalog = report;
    return EVWIRE_CATALOG;
}

static evwire_finding system_catalogs(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_system *system = walk->system_decl;
    for (uint16_t subsystem = 0; subsystem < system->subsystem_count; subsystem++) {
        evwire_finding finding;
        evwire_enter_subsystem(walk, subsystem);
        finding = catalog_holds(walk, system->subsystems[subsystem].catalog);
        if (finding != EVWIRE_OK) return finding;
    }
    evwire_enter_subsystem(walk, EVWIRE_NONE);
    if (system->foreign == NULL) return EVWIRE_OK;
    return catalog_holds(walk, system->foreign);
}

evwire_finding evwire_find_catalog(evwire_walk *walk) {
    evwire_finding finding = catalog_holds(walk, &ev_rt_catalog);
    if (finding != EVWIRE_OK) return finding;
    return evwire_each_system(walk, system_catalogs);
}

static evwire_finding subsystem_scope(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    uint16_t scope = walk->subsystem_decl->catalog->scope;
    if (scope < EV_SCOPE_FIRST_SUBSYSTEM || scope > EV_SCOPE_LAST_SUBSYSTEM) {
        return evwire_fail(walk, EVWIRE_SCOPE, EVWIRE_NONE, EVWIRE_NONE);
    }
    for (uint16_t earlier = 0; earlier < walk->subsystem; earlier++) {
        if (walk->system_decl->subsystems[earlier].catalog->scope == scope) {
            return evwire_fail(walk, EVWIRE_SCOPE, EVWIRE_NONE, earlier);
        }
    }
    return EVWIRE_OK;
}

static evwire_finding foreign_scope(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_catalog *foreign = walk->system_decl->foreign;
    if (foreign == NULL || foreign->scope == EV_SCOPE_FOREIGN) return EVWIRE_OK;
    return evwire_fail(walk, EVWIRE_SCOPE, EVWIRE_NONE, EVWIRE_NONE);
}

evwire_finding evwire_find_scope(evwire_walk *walk) {
    evwire_finding finding = evwire_each_subsystem(walk, subsystem_scope);
    if (finding != EVWIRE_OK) return finding;
    return evwire_each_system(walk, foreign_scope);
}

static uint16_t catalog_count(const ev_system *system) {
    return (uint16_t)(system->subsystem_count + (system->foreign == NULL ? 1u : 2u));
}

static const ev_catalog *catalog_at(const ev_system *system, uint16_t index) {
    if (index == 0) return &ev_rt_catalog;
    if (index <= system->subsystem_count) return system->subsystems[index - 1].catalog;
    return system->foreign;
}

static uint16_t clash_in(const ev_catalog *catalog, uint16_t limit, const ev_entry *entry) {
    for (uint16_t index = 0; index < limit; index++) {
        const ev_entry *listed = catalog->entries[index];
        if (listed != entry && evwire_same_name(listed->name, entry->name)) {
            return evwire_kind_at(catalog->scope, index);
        }
    }
    return EVWIRE_NONE;
}

static uint16_t clash_before(const ev_system *system, uint16_t catalog, uint16_t index) {
    const ev_entry *entry = catalog_at(system, catalog)->entries[index];
    for (uint16_t earlier = 0; earlier <= catalog; earlier++) {
        const ev_catalog *listed = catalog_at(system, earlier);
        uint16_t kind = clash_in(listed, earlier == catalog ? index : listed->entry_count, entry);
        if (kind != EVWIRE_NONE) return kind;
    }
    return EVWIRE_NONE;
}

static evwire_finding catalog_clash(evwire_walk *walk, uint16_t catalog) {
    const ev_catalog *listed = catalog_at(walk->system_decl, catalog);
    evwire_enter_subsystem(walk, EVWIRE_NONE);
    if (catalog >= 1 && catalog <= walk->system_decl->subsystem_count) evwire_enter_subsystem(walk, (uint16_t)(catalog - 1u));
    for (uint16_t index = 0; index < listed->entry_count; index++) {
        uint16_t other = clash_before(walk->system_decl, catalog, index);
        if (other != EVWIRE_NONE) {
            return evwire_fail(walk, EVWIRE_ENTRY_CLASH, evwire_kind_at(listed->scope, index), other);
        }
    }
    return EVWIRE_OK;
}

static evwire_finding system_clash(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    for (uint16_t catalog = 0; catalog < catalog_count(walk->system_decl); catalog++) {
        evwire_finding finding = catalog_clash(walk, catalog);
        if (finding != EVWIRE_OK) return finding;
    }
    return EVWIRE_OK;
}

evwire_finding evwire_find_entry_clash(evwire_walk *walk) {
    return evwire_each_system(walk, system_clash);
}

static uint16_t own_lister(const ev_system *system, const ev_entry *entry) {
    for (uint16_t subsystem = 0; subsystem < system->subsystem_count; subsystem++) {
        if (evwire_listed_at(system->subsystems[subsystem].catalog, entry) != EVWIRE_NONE) return subsystem;
    }
    return EVWIRE_NONE;
}

static bool owned_elsewhere(const ev_application *application, uint16_t system, const ev_entry *entry) {
    for (uint16_t other = 0; other < application->system_count; other++) {
        if (other != system && own_lister(application->systems[other], entry) != EVWIRE_NONE) return true;
    }
    return false;
}

static evwire_finding foreign_owned(const evwire_visit *visit) {
    evwire_walk *walk = visit->walk;
    const ev_catalog *foreign = walk->system_decl->foreign;
    for (uint16_t index = 0; foreign != NULL && index < foreign->entry_count; index++) {
        const ev_entry *entry = foreign->entries[index];
        uint16_t kind = evwire_kind_at(EV_SCOPE_FOREIGN, index);
        uint16_t lister = own_lister(walk->system_decl, entry);
        if (lister != EVWIRE_NONE) return evwire_fail(walk, EVWIRE_FOREIGN, kind, lister);
        if (!owned_elsewhere(walk->application, walk->system, entry)) {
            return evwire_fail(walk, EVWIRE_FOREIGN, kind, EVWIRE_NONE);
        }
    }
    return EVWIRE_OK;
}

evwire_finding evwire_find_foreign(evwire_walk *walk) {
    if (walk->mode == EVWIRE_BENCH) return EVWIRE_OK;
    return evwire_each_system(walk, foreign_owned);
}
