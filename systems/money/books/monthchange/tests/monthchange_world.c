#include "systems/money/books/monthchange/tests/monthchange_world.h"

bool monthchange_changed_october(void) {
    return world_clean_month() && world_close("2026-10-01", world_utc("2026-11-09", WORLD_NOON)) &&
           monthcheck_world_cash("2026-10-20", LEDGER_SHARED_IN, 700) != 0;
}

bool monthchange_bench_with_world(void) {
    return monthchange_bench_open() && monthchange_bench_preset_world() == EVTEST_OK;
}
