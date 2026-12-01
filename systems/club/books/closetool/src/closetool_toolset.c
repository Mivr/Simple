#include "systems/club/books/closetool/closetool.h"

static bool closetool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t closetool_toolset = {
    .name = "monthend",
    .tools = NULL,
    .n_tools = 0,
    .ctx_bytes = sizeof(closetool_ctx_t),
    .bind = closetool_bind,
};
