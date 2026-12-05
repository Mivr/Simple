#include <string.h>

#include "tools/dump/new/dump_new.h"

const dump_new_row dump_new_rows[] = {
    {"venue.calendar", DUMP_NEW_COMPARED},
    {"venue.people", DUMP_NEW_COMPARED},
    {"reservations.book", DUMP_NEW_COMPARED},
    {"people.seed", DUMP_NEW_STARTING_EMPTY},
    {"declare.table", DUMP_NEW_STARTING_EMPTY},
    {"declare.progress", DUMP_NEW_STARTING_EMPTY},
    {"call.starts", DUMP_NEW_STARTING_EMPTY},
    {"caller.emails", DUMP_NEW_STARTING_EMPTY},
    {"endpoints.table", DUMP_NEW_STARTING_EMPTY},
    {"signin.keys", DUMP_NEW_STARTING_EMPTY},
    {"signin.limiter", DUMP_NEW_STARTING_EMPTY},
    {"signin.pace", DUMP_NEW_STARTING_EMPTY},
    {"outcall.calls", DUMP_NEW_STARTING_EMPTY},
    {"outcall.blobs", DUMP_NEW_STARTING_EMPTY},
    {"mcpserve.calls", DUMP_NEW_STARTING_EMPTY},
    {"feedback.book", DUMP_NEW_STARTING_EMPTY},
    {"venue.money", DUMP_NEW_STARTING_EMPTY},
    {"staff.contracts", DUMP_NEW_STARTING_EMPTY},
    {"staff.roster", DUMP_NEW_STARTING_EMPTY},
    {"staff.labourwatch_raises", DUMP_NEW_STARTING_EMPTY},
    {"notify.list", DUMP_NEW_STARTING_EMPTY},
    {"front.people", DUMP_NEW_STARTING_EMPTY},
};

const size_t dump_new_row_count = sizeof dump_new_rows / sizeof dump_new_rows[0];

const dump_new_row *dump_new_row_of(const char *selector) {
    if (selector == NULL) return NULL;
    for (size_t index = 0; index < dump_new_row_count; index++) {
        if (strcmp(dump_new_rows[index].name, selector) == 0) return &dump_new_rows[index];
    }
    return NULL;
}
