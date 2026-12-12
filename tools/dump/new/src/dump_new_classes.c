#include <string.h>

#include "tools/dump/new/dump_new.h"

const dump_new_row dump_new_rows[] = {
    {"venue.calendar", DUMP_NEW_COMPARED, "calendar.counts", NULL},
    {"venue.people", DUMP_NEW_COMPARED, "people.counts", NULL},
    {"reservations.book", DUMP_NEW_COMPARED, "reservations.counts", NULL},
    {"people.seed", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"declare.table", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"declare.progress", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"call.starts", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"caller.emails", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"endpoints.table", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"signin.keys", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"signin.limiter", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"signin.pace", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"outcall.calls", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"outcall.blobs", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"mcpserve.calls", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"feedback.book", DUMP_NEW_COMPARED, "feedback.counts", NULL},
    {"venue.money", DUMP_NEW_DERIVED, "money.venue_counts", NULL},
    {"staff.contracts", DUMP_NEW_COMPARED, "contracts.counts", NULL},
    {"staff.roster", DUMP_NEW_COMPARED, "shifts.counts", NULL},
    {"staff.labourwatch_raises", DUMP_NEW_DERIVED, "labour.counts", NULL},
    {"notify.list", DUMP_NEW_COMPARED, "notify.counts", NULL},
    {"front.people", DUMP_NEW_DERIVED, "front.people_counts", NULL},
    {"money.forecast", DUMP_NEW_COMPARED, "money.forecast_counts", NULL},
    {"pos.menu", DUMP_NEW_COMPARED, "pos.counts", NULL},
    {"bank.wallet", DUMP_NEW_COMPARED, "bank.wallet_counts", NULL},
    {"bank.payreq_raises", DUMP_NEW_DERIVED, "payreq.counts", NULL},
    {"bank.payreq_reasons", DUMP_NEW_COMPARED, "bank.request_counts", NULL},
    {"invoices.watch_raises", DUMP_NEW_DERIVED, "watch.counts", NULL},
    {"books.book", DUMP_NEW_COMPARED, "books.bank_counts", NULL},
    {"books.matches", DUMP_NEW_COMPARED, "books.recon_counts", NULL},
    {"books.fiscal", DUMP_NEW_COMPARED, "books.fiscal_counts", NULL},
    {"books.months", DUMP_NEW_COMPARED, "monthend.counts", NULL},
    {"books.monthcheck_raises", DUMP_NEW_DERIVED, "monthcheck.counts", NULL},
    {"books.monthchange_raises", DUMP_NEW_DERIVED, "monthchange.counts", NULL},
    {"money.sales_shared", DUMP_NEW_COMPARED, "money.sales_counts", NULL},
    {"money.ledger_shared", DUMP_NEW_COMPARED, "cash.counts", NULL},
    {"money.bank", DUMP_NEW_COMPARED, "bank.card_counts", NULL},
    {"money.invoices", DUMP_NEW_COMPARED, "invoices.counts", NULL},
    {"money.venue", DUMP_NEW_DERIVED, "money_venue.counts", NULL},
    {"icash.sync", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"icash.session", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"icash.menu", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"icash.receipts", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"icash.tills", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"d1.sync", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"d1.walk", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"d1.brands", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"viva.sync", DUMP_NEW_DERIVED, "viva_sync.counts", NULL},
    {"viva.walk", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"viva.config", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
    {"outside.venue", DUMP_NEW_DERIVED, "outside_venue.counts", NULL},
    {"outside.money", DUMP_NEW_DERIVED, "outside_money.counts", NULL},
    {"outside.status", DUMP_NEW_STARTING_EMPTY, NULL, NULL},
};

const size_t dump_new_row_count = sizeof dump_new_rows / sizeof dump_new_rows[0];

const dump_new_row *dump_new_row_of(const char *selector) {
    if (selector == NULL) return NULL;
    for (size_t index = 0; index < dump_new_row_count; index++) {
        if (strcmp(dump_new_rows[index].name, selector) == 0) return &dump_new_rows[index];
    }
    return NULL;
}

const char *const dump_new_no_old_keys[] = {
    "labour.raised",       "labour.counts",     "money.venue_night",
    "money.venue_hour",    "money.venue_device", "money.venue_counts",
    "front.person",        "front.people_counts",
    "payreq.raised",       "payreq.counts",      "watch.raised",
    "watch.counts",        "monthcheck.raised",  "monthcheck.counts", "monthchange.raised", "monthchange.counts",
    "money_venue.event",   "money_venue.person", "money_venue.counts",
    "viva_sync.raised",    "viva_sync.counts",   "outside_venue.event",
    "outside_venue.series", "outside_venue.record", "outside_venue.change",
    "outside_venue.counts", "outside_money.item", "outside_money.group",
    "outside_money.category", "outside_money.change", "outside_money.receipt",
    "outside_money.sales_night", "outside_money.card_night", "outside_money.wallet",
    "outside_money.counts",
};

const size_t dump_new_no_old_key_count = sizeof dump_new_no_old_keys / sizeof dump_new_no_old_keys[0];

bool dump_new_has_no_old_line(const char *line) {
    size_t length = 0;
    if (line == NULL) return false;
    while (line[length] != '\0' && line[length] != ' ') length++;
    for (size_t index = 0; index < dump_new_no_old_key_count; index++) {
        const char *key = dump_new_no_old_keys[index];
        if (strlen(key) == length && memcmp(key, line, length) == 0) return true;
    }
    return false;
}
