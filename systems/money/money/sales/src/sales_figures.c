#include <string.h>

#include "systems/money/money/sales/src/sales_glue.h"
#include "systems/money/money/sales/src/sales_night.h"

bool sales_night_figures_of(const money_sales_shared_sales *part, int32_t night, sales_figures *figures) {
    sales_change change;
    if (figures == NULL) return false;
    memset(figures, 0, sizeof *figures);
    if (part == NULL || !sales_change_open(&change, part, night, part->taken_up_to_utc)) return false;
    sales_change_fixed(&change, &figures->fixed);
    sales_change_hours(&change, (unsigned char *)figures->hours);
    return true;
}

void sales_change_publish(const sales_change *change, ev_out *out) {
    money_sales_night_figures fixed;
    unsigned char *tail;
    sales_change_fixed(change, &fixed);
    tail = sales_emit_night_figures(out, &fixed, SALES_FIGURES_TAIL_BYTES);
    if (tail == NULL) return;
    sales_change_hours(change, tail);
    ev_commit(out);
}
