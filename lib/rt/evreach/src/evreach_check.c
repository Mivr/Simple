#include "lib/rt/evreach/evreach.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreach/src/evreach_internal.h"

typedef struct evreach_step {
    evwire_finding finding;
    evreach_rule find;
    bool strict_only;
} evreach_step;

static const evreach_step STEPS[] = {
    {EVWIRE_UNKNOWN_SELECTOR, evreach_find_unknown_selector, false},
    {EVWIRE_READ_OUTSIDE, evreach_find_read_outside, false},
    {EVWIRE_READ_SIZE, evreach_find_read_size, false},
    {EVWIRE_ROUTE, evreach_find_route, false},
    {EVWIRE_CROSS_WITHOUT_LINK, evreach_find_cross_without_link, true},
    {EVWIRE_NO_SUBSCRIBER, evreach_find_no_subscriber, true},
};

_Static_assert(sizeof STEPS / sizeof STEPS[0] == EVWIRE_NO_SUBSCRIBER - EVWIRE_MODULE_CLASH,
               "one step per finding 17 to 22");

static evwire_finding run_steps(evreach_walk *walk, evwire_mode mode) {
    for (size_t index = 0; index < sizeof STEPS / sizeof STEPS[0]; index++) {
        if (STEPS[index].strict_only && mode != EVWIRE_STRICT) continue;
        if (STEPS[index].find(walk)) return STEPS[index].finding;
    }
    return EVWIRE_OK;
}

evwire_finding evreach_check(const evwire_args *args, evwire_report *report) {
    evreach_walk walk;
    evwire_finding finding = evwire_check(args, report);
    if (finding != EVWIRE_OK) return finding;
    evreach_walk_start(&walk, args->application);
    finding = run_steps(&walk, args->mode);
    if (finding == EVWIRE_OK) evreach_report_clear(&walk.report);
    walk.report.finding = finding;
    if (report != NULL) *report = walk.report;
    return finding;
}
