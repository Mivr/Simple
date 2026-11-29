#include "systems/club/money/moneytool/moneytool.h"

static bool moneytool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t moneytool_toolset = {
    "money", NULL, 0, sizeof(moneytool_ctx_t), moneytool_bind,
};
