#include "tools/dump/old/dump_old.h"

const dump_old_printer dump_old_printers[] = {
    {"calendar", dump_old_calendar, DUMP_OLD_PHASE3},
    {"people", dump_old_people, DUMP_OLD_PHASE3},
    {"reservations", dump_old_reservations, DUMP_OLD_PHASE3},
    {"feedback", dump_old_feedback, DUMP_OLD_VENUE},
    {"shifts", dump_old_shifts, DUMP_OLD_VENUE},
    {"contracts", dump_old_contracts, DUMP_OLD_VENUE},
    {"notify", dump_old_notify, DUMP_OLD_NOTIFY},
    {"money", dump_old_money, DUMP_OLD_MONEY},
    {"cash", dump_old_cash, DUMP_OLD_MONEY},
    {"pos", dump_old_pos, DUMP_OLD_MONEY},
    {"bank", dump_old_bank, DUMP_OLD_MONEY},
    {"invoices", dump_old_invoices, DUMP_OLD_MONEY},
    {"books", dump_old_books, DUMP_OLD_MONEY},
    {"monthend", dump_old_monthend, DUMP_OLD_MONEY},
    {"sync", dump_old_sync, DUMP_OLD_PHASE3},
};

const size_t dump_old_printer_count = sizeof dump_old_printers / sizeof dump_old_printers[0];
