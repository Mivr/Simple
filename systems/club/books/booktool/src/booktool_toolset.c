#include "systems/club/books/booktool/booktool.h"

static bool booktool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t booktool_toolset = {
    .name = "books",
    .tools = NULL,
    .n_tools = 0,
    .ctx_bytes = sizeof(booktool_ctx_t),
    .bind = booktool_bind,
};
