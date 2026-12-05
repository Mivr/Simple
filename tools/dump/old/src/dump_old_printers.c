#include "tools/dump/old/dump_old.h"

const dump_old_printer dump_old_printers[] = {
    {"calendar", dump_old_calendar},
    {"people", dump_old_people},
    {"reservations", dump_old_reservations},
    {"feedback", dump_old_feedback},
    {"shifts", dump_old_shifts},
    {"contracts", dump_old_contracts},
    {"sync", dump_old_sync},
};

const size_t dump_old_printer_count = sizeof dump_old_printers / sizeof dump_old_printers[0];
