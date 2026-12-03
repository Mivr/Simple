#include <string.h>

#include "systems/money/pos/changes/tests/changes_fuzz.h"

static void apply(void) {
    pos_request_add add = bench_add("Боза", 300, BENCH_SOFT);
    pos_request_change reprice = bench_reprice(2, 220);
    pos_request_change rename = bench_rename(3, "Лимонада домашна");
    pos_request_category_change heading = bench_category_rename(BENCH_HOT, "Топли");
    fuzz_require(bench_request_add(&add) != UINT32_MAX);
    fuzz_require(bench_request(&reprice) != UINT32_MAX);
    fuzz_require(bench_request(&rename) != UINT32_MAX);
    fuzz_require(bench_refused(3, 1, "Name is too long") != UINT32_MAX);
    fuzz_require(bench_category_add("Ядки") != UINT32_MAX);
    fuzz_require(bench_category_change(&heading) != UINT32_MAX);
}

void fuzz_seed(items_menu *menu) {
    fuzz_require(bench_open_listed());
    apply();
    memcpy(menu, bench_menu(), sizeof *menu);
}
