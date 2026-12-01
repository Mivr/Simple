#include "systems/club/books/monthcheck/monthcheck.h"

bool monthcheck_check(const monthcheck_inputs_t *inputs, int32_t month_day, int32_t today, monthcheck_t *out) {
    (void)inputs;
    (void)month_day;
    (void)today;
    (void)out;
    return false;
}

bool monthcheck_figures(const monthcheck_inputs_t *inputs, int32_t month_day, monthend_figures_t *out) {
    (void)inputs;
    (void)month_day;
    (void)out;
    return false;
}

int32_t monthcheck_first_month(const monthcheck_inputs_t *inputs) {
    (void)inputs;
    return 0;
}
