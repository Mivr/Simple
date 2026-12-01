#include "systems/club/books/fiscal/fiscal.h"

#include "systems/club/books/monthend/monthend.h"

const ev_type_t fiscal_types[] = {
    {FISCAL_PUT_DEVICE, FISCAL_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(fiscal_device_t), "fiscal.put_device"},
    {FISCAL_PUT_REPORT, FISCAL_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(fiscal_report_t), "fiscal.put_report"},
    {FISCAL_DEVICE_SET, FISCAL_TYPE_VERSION, EV_DURABLE, 0, sizeof(fiscal_device_t), "fiscal.device_set"},
    {FISCAL_REPORT_SET, FISCAL_TYPE_VERSION, EV_DURABLE, 0, sizeof(fiscal_report_t), "fiscal.report_set"},
    {FISCAL_REJECTED, FISCAL_TYPE_VERSION, EV_DURABLE, 0, sizeof(fiscal_rejected_t), "fiscal.rejected"},
};

const size_t fiscal_n_types = sizeof(fiscal_types) / sizeof(fiscal_types[0]);

_Static_assert(sizeof(fiscal_types) / sizeof(fiscal_types[0]) == 5, "two commands and three facts");
_Static_assert((int)MONTHEND_REPORT_PAYMENTS == (int)FISCAL_REPORT_PAYMENTS, "a waiver names a fiscal report kind");
_Static_assert((int)MONTHEND_REPORT_VAT == (int)FISCAL_REPORT_VAT, "a waiver names a fiscal report kind");
_Static_assert(MONTHEND_DEVICE_SUBJECT_MAX == FISCAL_DEVICES_CAP, "a waiver subject is a device id");

static const uint16_t fiscal_commands[] = {FISCAL_PUT_DEVICE, FISCAL_PUT_REPORT};

static const uint16_t fiscal_facts[] = {FISCAL_DEVICE_SET, FISCAL_REPORT_SET, FISCAL_REJECTED};

static const uint8_t fiscal_reads[] = {FISCAL_SLICE, MONTHEND_SLICE};

static const club_fold_t fiscal_folds[] = {
    {
        .slice = FISCAL_SLICE,
        .bytes = sizeof(fiscal_slice_t),
        .fn = fiscal_fold,
        .in = fiscal_facts,
        .n_in = sizeof fiscal_facts / sizeof fiscal_facts[0],
        .name = "fiscal",
    },
};

static const club_reactor_t fiscal_reactors[] = {
    {
        .fn = fiscal_react,
        .in = fiscal_commands,
        .n_in = sizeof fiscal_commands / sizeof fiscal_commands[0],
        .reads = fiscal_reads,
        .n_reads = sizeof fiscal_reads / sizeof fiscal_reads[0],
        .emits = fiscal_facts,
        .n_emits = sizeof fiscal_facts / sizeof fiscal_facts[0],
        .max_emit = FISCAL_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "fiscal",
    },
};

const club_module_t fiscal_module = {
    .name = "fiscal",
    .types = fiscal_types,
    .n_types = sizeof(fiscal_types) / sizeof(fiscal_types[0]),
    .folds = fiscal_folds,
    .n_folds = sizeof fiscal_folds / sizeof fiscal_folds[0],
    .reactors = fiscal_reactors,
    .n_reactors = sizeof fiscal_reactors / sizeof fiscal_reactors[0],
};
