#include "lib/rt/evplan/tests/box.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static plan_box the_box;

static bool all_guard(const void *bytes, size_t size) {
    const unsigned char *byte = bytes;
    for (size_t index = 0; index < size; index++) {
        if (byte[index] != BOX_GUARD) return false;
    }
    return true;
}

plan_box *box_open(void) {
    memset(&the_box, BOX_GUARD, sizeof the_box);
    memset(&the_box.plan, 0, sizeof the_box.plan);
    memset(&the_box.report, 0x5A, sizeof the_box.report);
    return &the_box;
}

evplan_rc box_build_with(const ev_application *application, evwire_mode mode, const evplan_counts *caps) {
    evplan_args args = {.application = application, .mode = mode};
    args.tables = (evplan_tables){.kinds = &the_box.kinds[1], .kind_cap = caps->kinds, .refs = &the_box.refs[1],
                                  .ref_cap = caps->refs, .instances = &the_box.instances[1],
                                  .instance_cap = caps->instances};
    return evplan_build(&the_box.plan, &args, &the_box.report);
}

evplan_rc box_build(const ev_application *application, evwire_mode mode) {
    box_open();
    if (!evplan_need(application, &the_box.need)) the_box.need = (evplan_counts){BOX_KINDS, BOX_REFS, BOX_INSTANCES};
    if (the_box.need.kinds > BOX_KINDS || the_box.need.refs > BOX_REFS || the_box.need.instances > BOX_INSTANCES) {
        return EVPLAN_MEMORY;
    }
    return box_build_with(application, mode, &the_box.need);
}

bool box_guards_hold(void) {
    uint32_t kinds = the_box.need.kinds;
    uint32_t refs = the_box.need.refs;
    uint32_t instances = the_box.need.instances;
    if (!all_guard(&the_box.kinds[0], sizeof the_box.kinds[0])) return false;
    if (!all_guard(&the_box.kinds[kinds + 1], sizeof the_box.kinds[0] * (BOX_KINDS + 1 - kinds))) return false;
    if (!all_guard(&the_box.refs[0], sizeof the_box.refs[0])) return false;
    if (!all_guard(&the_box.refs[refs + 1], sizeof the_box.refs[0] * (BOX_REFS + 1 - refs))) return false;
    if (!all_guard(&the_box.instances[0], sizeof the_box.instances[0])) return false;
    return all_guard(&the_box.instances[instances + 1], sizeof the_box.instances[0] * (BOX_INSTANCES + 1 - instances));
}

bool box_tables_untouched(void) {
    if (!all_guard(the_box.kinds, sizeof the_box.kinds)) return false;
    if (!all_guard(the_box.refs, sizeof the_box.refs)) return false;
    return all_guard(the_box.instances, sizeof the_box.instances);
}

const evplan *box_plan(void) {
    return &the_box.plan;
}

const evwire_report *box_report(void) {
    return &the_box.report;
}
