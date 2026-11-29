#pragma once

#include "systems/club/base/kit/kit.h"

enum {
    RESVTOOL_LIST_CAP = 64,
    RESVTOOL_EVENTS_CAP = 8,
    RESVTOOL_HISTORY_CAP = 32,
    RESVTOOL_FACTS_CAP = 8
};

typedef struct {
    club_env_t env;
} resvtool_ctx_t;

extern const club_toolset_t resvtool_toolset;
