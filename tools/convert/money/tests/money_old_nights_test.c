#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/convert/money/tests/money_generated.h"
#include "tools/convert/money/tests/money_old_sales.h"
#include "tools/convert/money/tests/money_oldlog.h"

static int32_t nights[NIGHTS_MAX];

static void t_the_old_code_gives_the_pinned_figures(ctest_t *test) {
    figures_pin pin = {0, 0, 0, 0, 0, 0, 0};
    for (uint64_t seed = 1; seed <= FIGURE_LOGS; seed++) {
        uint64_t size = 0;
        const unsigned char *log;
        uint32_t count;
        generated_log(seed, false);
        log = kit_log_bytes(&size);
        CHECK(test, old_sales_fold_log(log, size));
        count = generated_nights(nights, NIGHTS_MAX);
        for (uint32_t index = 0; index < count; index++) {
            night_view view;
            old_sales_view(nights[index], &view);
            figures_add(&pin, &view);
        }
        pin.logs++;
    }
    CHECK_EQ_U64(test, pin.logs, pinned_figures.logs);
    CHECK_EQ_U64(test, pin.nights, pinned_figures.nights);
    CHECK_EQ_U64(test, pin.digest, pinned_figures.digest);
    CHECK_EQ_U64(test, pin.from_receipts, pinned_figures.from_receipts);
    CHECK_EQ_U64(test, pin.from_totals, pinned_figures.from_totals);
    CHECK_EQ_U64(test, pin.finals, pinned_figures.finals);
    CHECK_EQ_U64(test, pin.busy_hours, pinned_figures.busy_hours);
}

CTEST_SUITE("money_convert_old_nights", {"the_old_code_gives_the_pinned_figures", t_the_old_code_gives_the_pinned_figures})
