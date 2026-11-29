#include "systems/club/staff/shifttool/shifttool.h"

static bool shifttool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t shifttool_toolset = {
    "shifttool", NULL, 0, sizeof(shifttool_ctx_t), shifttool_bind,
};
