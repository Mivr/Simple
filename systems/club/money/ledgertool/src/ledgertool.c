#include "systems/club/money/ledgertool/ledgertool.h"

static bool ledgertool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t ledgertool_toolset = {
    "cash", NULL, 0, sizeof(ledgertool_ctx_t), ledgertool_bind,
};
