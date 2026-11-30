#include "systems/club/invoices/invtool/invtool.h"

static bool invtool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t invtool_toolset = {
    "invoices", NULL, 0, sizeof(invtool_ctx_t), invtool_bind,
};
