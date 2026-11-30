#include "systems/club/notify/alerttool/alerttool.h"

static bool alerttool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t alerttool_toolset = {
    "notifications", NULL, 0, sizeof(alerttool_ctx_t), alerttool_bind,
};
