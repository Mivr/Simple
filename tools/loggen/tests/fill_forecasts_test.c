#include "tools/loggen/tests/fillkit.h"

static void t_fill_variant_reaches_every_cap(ctest_t *test) {
    fillkit_run_shard(test, 4);
}

CTEST_SUITE("loggen_fill_forecasts", {"fill_variant_reaches_every_cap", t_fill_variant_reaches_every_cap})
