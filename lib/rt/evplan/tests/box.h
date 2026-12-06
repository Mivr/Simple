#ifndef LIB_RT_EVPLAN_TESTS_BOX_H
#define LIB_RT_EVPLAN_TESTS_BOX_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum { BOX_KINDS = 96, BOX_REFS = 160, BOX_INSTANCES = 40, BOX_GUARD = 0xA5 };

typedef struct plan_box {
    evplan plan;
    evplan_kind kinds[BOX_KINDS + 2];
    evplan_ref refs[BOX_REFS + 2];
    evplan_instance instances[BOX_INSTANCES + 2];
    evplan_counts need;
    evwire_report report;
} plan_box;

plan_box *box_open(void);
evplan_rc box_build(const ev_application *application, evwire_mode mode);
evplan_rc box_build_with(const ev_application *application, evwire_mode mode, const evplan_counts *caps);
bool box_guards_hold(void);
bool box_tables_untouched(void);
const evplan *box_plan(void);
const evwire_report *box_report(void);

#endif
