#ifndef POSTOOL_H
#define POSTOOL_H

#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/kit/kit.h"
#include "systems/club/pos/catalog/catalog.h"

enum { POSTOOL_TEXT_BUDGET = 24000, POSTOOL_FACTS_CAP = POS_MAX_EMIT };

typedef struct {
    club_env_t env;
    uint32_t keys[POS_ITEMS_CAP];
    ev_t facts[POSTOOL_FACTS_CAP];
} postool_ctx_t;

extern const club_toolset_t postool_toolset;
#endif
