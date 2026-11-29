#include "systems/club/reservations/resvtool/resvtool.h"

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/reservations/resv/resv.h"

static bool resvtool_bind(void *ctx, const club_env_t *env) {
    (void)ctx;
    (void)env;
    return false;
}

const club_toolset_t resvtool_toolset = {
    .name = "reservations",
    .tools = NULL,
    .n_tools = 0,
    .ctx_bytes = sizeof(resvtool_ctx_t),
    .bind = resvtool_bind,
};
