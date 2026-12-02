#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/src/evwire_internal.h"

static const evwire_rule RULES[] = {
    evwire_find_arg,           evwire_find_too_many,     evwire_find_name,           evwire_find_name_twice,
    evwire_find_catalog,       evwire_find_scope,        evwire_find_entry_clash,    evwire_find_foreign,
    evwire_find_instance,      evwire_find_slot,         evwire_find_unknown_kind,   evwire_find_entry_mismatch,
    evwire_find_runtime_kind,  evwire_find_handler_twice, evwire_find_internal_crosses, evwire_find_module_clash,
};

static const char *const NAMES[] = {
    "ok",
    "declaration-malformed",
    "too-many",
    "name-malformed",
    "name-twice",
    "catalog-layout",
    "scope-taken",
    "entry-name-clash",
    "foreign-not-owned",
    "instance-malformed",
    "slot-unresolved",
    "kind-unknown",
    "entry-mismatch",
    "runtime-kind",
    "handler-twice",
    "internal-event-crosses-subsystem",
    "module-name-clash",
    "selector-unknown",
    "read-outside-subsystem",
    "read-size",
    "route-malformed",
    "cross-system-without-link",
    "event-without-subscriber",
    "cascade-cycle",
    "step-budget-exceeded",
    "inbox-too-small",
};

static const char UNKNOWN_NAME[] = "unknown-finding";

_Static_assert(sizeof RULES / sizeof RULES[0] == EVWIRE_MODULE_CLASH, "one rule per finding 1 to 16");
_Static_assert(sizeof NAMES / sizeof NAMES[0] == EVWIRE_INBOX + 1, "one name per finding and ok");

static bool args_hold(const evwire_args *args) {
    if (args == NULL || args->application == NULL) return false;
    return args->mode == EVWIRE_STRICT || args->mode == EVWIRE_BENCH;
}

static evwire_finding run_rules(evwire_walk *walk) {
    for (size_t index = 0; index < sizeof RULES / sizeof RULES[0]; index++) {
        evwire_finding finding = RULES[index](walk);
        if (finding != EVWIRE_OK) return finding;
    }
    return EVWIRE_OK;
}

evwire_finding evwire_check(const evwire_args *args, evwire_report *report) {
    evwire_walk walk;
    evwire_finding finding = EVWIRE_ARG;
    evwire_walk_start(&walk, args);
    if (args_hold(args)) finding = run_rules(&walk);
    if (finding == EVWIRE_OK) evwire_report_clear(&walk.report);
    walk.report.finding = finding;
    if (report != NULL) *report = walk.report;
    return finding;
}

const char *evwire_finding_name(evwire_finding finding) {
    if ((uint32_t)finding > (uint32_t)EVWIRE_INBOX) return UNKNOWN_NAME;
    return NAMES[finding];
}
