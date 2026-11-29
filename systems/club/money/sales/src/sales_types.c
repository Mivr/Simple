#include "systems/club/money/sales/sales.h"

const ev_type_t sales_types[] = {
    {SALES_PUT_RECEIPT, SALES_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(sales_receipt_t), "sales.put_receipt"},
    {SALES_PUT_NIGHT_TOTALS, SALES_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(sales_night_totals_t),
     "sales.put_night_totals"},
    {SALES_PUT_TAKEN_UP_TO, SALES_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(sales_taken_up_to_t),
     "sales.put_taken_up_to"},
    {SALES_RECEIPT_SET, SALES_TYPE_VERSION, EV_DURABLE, 0, sizeof(sales_receipt_t), "sales.receipt_set"},
    {SALES_NIGHT_TOTALS_SET, SALES_TYPE_VERSION, EV_DURABLE, 0, sizeof(sales_night_totals_t),
     "sales.night_totals_set"},
    {SALES_NIGHT_TOTALS_DROPPED, SALES_TYPE_VERSION, EV_DURABLE, 0, sizeof(sales_night_totals_t),
     "sales.night_totals_dropped"},
    {SALES_TAKEN_UP_TO, SALES_TYPE_VERSION, EV_DURABLE, 0, sizeof(sales_taken_up_to_t), "sales.taken_up_to"},
    {SALES_REJECTED, SALES_TYPE_VERSION, EV_DURABLE, 0, sizeof(sales_rejected_t), "sales.rejected"},
};

const size_t sales_n_types = sizeof(sales_types) / sizeof(sales_types[0]);

_Static_assert(sizeof(sales_types) / sizeof(sales_types[0]) == 8, "three commands and five facts");

static const uint16_t sales_facts[] = {
    SALES_RECEIPT_SET, SALES_NIGHT_TOTALS_SET, SALES_NIGHT_TOTALS_DROPPED, SALES_TAKEN_UP_TO, SALES_REJECTED,
};

static const uint16_t sales_commands[] = {SALES_PUT_RECEIPT, SALES_PUT_NIGHT_TOTALS, SALES_PUT_TAKEN_UP_TO};

static const uint8_t sales_reads[] = {SALES_SLICE};

static const club_fold_t sales_folds[] = {
    {SALES_SLICE, sizeof(sales_slice_t), sales_fold, sales_facts, sizeof sales_facts / sizeof sales_facts[0],
     "sales"},
};

static const club_reactor_t sales_reactors[] = {
    {sales_react, sales_commands, sizeof sales_commands / sizeof sales_commands[0], sales_reads, sizeof sales_reads,
     sales_facts, sizeof sales_facts / sizeof sales_facts[0], 2, CLUB_RANK_DOMAIN, "sales"},
};

const club_module_t sales_module = {
    "sales", sales_types, sizeof sales_types / sizeof sales_types[0], sales_folds, 1, sales_reactors, 1,
};
