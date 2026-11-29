#include "systems/club/calendar/caltool/caltool.h"

static bool caltool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t caltool_toolset = {
    "caltool", NULL, 0, sizeof(caltool_bound_t), caltool_bind,
};
