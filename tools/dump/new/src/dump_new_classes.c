#include <string.h>

#include "tools/dump/new/dump_new.h"

const dump_new_row dump_new_rows[] = {
    {"venue.calendar", DUMP_NEW_COMPARED, "calendar.counts"},
    {"venue.people", DUMP_NEW_COMPARED, "people.counts"},
    {"reservations.book", DUMP_NEW_COMPARED, "reservations.counts"},
    {"people.seed", DUMP_NEW_STARTING_EMPTY, NULL},
    {"declare.table", DUMP_NEW_STARTING_EMPTY, NULL},
    {"declare.progress", DUMP_NEW_STARTING_EMPTY, NULL},
    {"call.starts", DUMP_NEW_STARTING_EMPTY, NULL},
    {"caller.emails", DUMP_NEW_STARTING_EMPTY, NULL},
    {"endpoints.table", DUMP_NEW_STARTING_EMPTY, NULL},
    {"signin.keys", DUMP_NEW_STARTING_EMPTY, NULL},
    {"signin.limiter", DUMP_NEW_STARTING_EMPTY, NULL},
    {"signin.pace", DUMP_NEW_STARTING_EMPTY, NULL},
    {"outcall.calls", DUMP_NEW_STARTING_EMPTY, NULL},
    {"outcall.blobs", DUMP_NEW_STARTING_EMPTY, NULL},
    {"mcpserve.calls", DUMP_NEW_STARTING_EMPTY, NULL},
    {"feedback.book", DUMP_NEW_COMPARED, "feedback.counts"},
    {"venue.money", DUMP_NEW_DERIVED, "money.venue_counts"},
    {"staff.contracts", DUMP_NEW_COMPARED, "contracts.counts"},
    {"staff.roster", DUMP_NEW_COMPARED, "shifts.counts"},
    {"staff.labourwatch_raises", DUMP_NEW_DERIVED, "labour.counts"},
    {"notify.list", DUMP_NEW_COMPARED, NULL},
    {"front.people", DUMP_NEW_DERIVED, NULL},
};

const size_t dump_new_row_count = sizeof dump_new_rows / sizeof dump_new_rows[0];

const dump_new_row *dump_new_row_of(const char *selector) {
    if (selector == NULL) return NULL;
    for (size_t index = 0; index < dump_new_row_count; index++) {
        if (strcmp(dump_new_rows[index].name, selector) == 0) return &dump_new_rows[index];
    }
    return NULL;
}
