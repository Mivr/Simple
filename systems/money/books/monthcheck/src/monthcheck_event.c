#include <stdint.h>

#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

void monthcheck_tally_event(const money_venue_venue *venue, const money_venue_shifts_event *event,
                            monthcheck_tally *tally) {
    money_venue_shifts_shift view[MONTHCHECK_SHIFTS_PER_EVENT];
    size_t count = money_venue_shifts_view(venue, event, view, MONTHCHECK_SHIFTS_PER_EVENT);
    for (size_t index = 0; index < count && index < MONTHCHECK_SHIFTS_PER_EVENT; index++) {
        if (view[index].person != 0) {
            tally->staffed++;
            if (view[index].pay_cents > 0) tally->pay_cents += view[index].pay_cents;
        }
        if ((view[index].flags & STAFF_ROW_TIMES_FIXED) == 0) tally->unfixed++;
    }
}
