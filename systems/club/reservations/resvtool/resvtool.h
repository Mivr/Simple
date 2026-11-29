#ifndef RESVTOOL_H
#define RESVTOOL_H

#include "systems/club/base/kit/kit.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/reservations/resv/resv.h"

enum {
    RESVTOOL_LIST_CAP = 64,
    RESVTOOL_EVENTS_CAP = 8,
    RESVTOOL_HISTORY_CAP = 32,
    RESVTOOL_FACTS_CAP = 8
};

typedef struct {
    club_env_t env;
    ev_t facts[RESVTOOL_FACTS_CAP];
    resv_view_t views[RESV_CAP + RESV_CHANGES_CAP];
    const resv_change_t *history[RESV_CHANGES_CAP];
    const cal_entry_t *events[RESVTOOL_EVENTS_CAP];
} resvtool_ctx_t;

extern const club_toolset_t resvtool_toolset;
#endif
