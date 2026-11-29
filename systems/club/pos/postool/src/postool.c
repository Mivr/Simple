#include "systems/club/pos/postool/postool.h"

static bool postool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t postool_toolset = {
    .name = "postool",
    .tools = NULL,
    .n_tools = 0,
    .ctx_bytes = sizeof(postool_ctx_t),
    .bind = postool_bind,
};
