#ifndef SYSTEMS_OUTSIDE_SYNC_SYNC_VIEW_SYNC_VIEW_H
#define SYSTEMS_OUTSIDE_SYNC_SYNC_VIEW_SYNC_VIEW_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/sync/catalog/sync_catalog.h"

enum { SYNC_VIEW_SHAPE_HEAD = 1, SYNC_VIEW_SHAPE_LINE = 2, SYNC_VIEW_SHAPE_TEXT = 3 };

enum {
    SYNC_VIEW_KEY_COUNT = 1,
    SYNC_VIEW_KEY_NAME = 2,
    SYNC_VIEW_KEY_TIME = 3,
    SYNC_VIEW_KEY_WAITING = 4,
    SYNC_VIEW_KEY_FAILED = 5,
    SYNC_VIEW_KEY_SKIPPED = 6,
    SYNC_VIEW_KEY_OUTCOME = 7,
    SYNC_VIEW_KEY_TEXT = 8
};

enum { SYNC_VIEW_UTC_OFFSET_S = 7200, SYNC_VIEW_ADAPTERS = 4 };

extern const ev_module sync_view_module;

#endif
