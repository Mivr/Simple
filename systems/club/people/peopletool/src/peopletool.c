#include "systems/club/people/peopletool/peopletool.h"

static bool peopletool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t peopletool_toolset = {
    "people", NULL, 0, sizeof(peopletool_ctx_t), peopletool_bind,
};
