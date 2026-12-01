#include "systems/club/books/monthcheck/src/monthcheck_internal.h"

void monthcheck_tally_event(const shifts_slice_t *shifts, const shifts_event_t *event, monthcheck_tally_t *tally) {
    shifts_shift_t view[MONTHCHECK_SHIFTS_PER_EVENT];
    size_t count = shifts_view(shifts, event, view, MONTHCHECK_SHIFTS_PER_EVENT);
    size_t index;
    for (index = 0; index < count; index++) {
        if (view[index].person != 0) {
            tally->staffed++;
            if (view[index].pay_cents > 0) tally->pay_cents += view[index].pay_cents;
        }
        if ((view[index].flags & SHIFTS_ROW_TIMES_FIXED) == 0) tally->unfixed++;
    }
}
