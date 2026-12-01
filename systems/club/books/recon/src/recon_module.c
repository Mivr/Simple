#include "systems/club/books/recon/recon.h"

#include "systems/club/books/monthend/monthend.h"

const ev_type_t recon_types[] = {
    {RECON_ADD_MEMBER, RECON_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(recon_member_t), "recon.add_member"},
    {RECON_DISSOLVE, RECON_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(recon_dissolve_t), "recon.dissolve"},
    {RECON_PUT_TEXT, RECON_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(textparts_part_t), "recon.put_text"},
    {RECON_MEMBER_ADDED, RECON_TYPE_VERSION, EV_DURABLE, 0, sizeof(recon_member_t), "recon.member_added"},
    {RECON_DISSOLVED, RECON_TYPE_VERSION, EV_DURABLE, 0, sizeof(recon_dissolve_t), "recon.dissolved"},
    {RECON_TEXT_SET, RECON_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "recon.text_set"},
    {RECON_REJECTED, RECON_TYPE_VERSION, EV_DURABLE, 0, sizeof(recon_rejected_t), "recon.rejected"},
};

const size_t recon_n_types = sizeof(recon_types) / sizeof(recon_types[0]);

_Static_assert(sizeof(recon_types) / sizeof(recon_types[0]) == 7, "three commands and four facts");

static const uint16_t recon_commands[] = {RECON_ADD_MEMBER, RECON_DISSOLVE, RECON_PUT_TEXT};

static const uint16_t recon_facts[] = {RECON_MEMBER_ADDED, RECON_DISSOLVED, RECON_TEXT_SET, RECON_REJECTED};

static const uint8_t recon_reads[] = {
    RECON_SLICE, BANKBOOK_SLICE, LEDGER_SLICE, INVOICES_SLICE, PAYREQ_SLICE, MONTHEND_SLICE,
};

static const club_fold_t recon_folds[] = {
    {
        .slice = RECON_SLICE,
        .bytes = sizeof(recon_slice_t),
        .fn = recon_fold,
        .in = recon_facts,
        .n_in = sizeof recon_facts / sizeof recon_facts[0],
        .name = "recon",
    },
};

static const club_reactor_t recon_reactors[] = {
    {
        .fn = recon_react,
        .in = recon_commands,
        .n_in = sizeof recon_commands / sizeof recon_commands[0],
        .reads = recon_reads,
        .n_reads = sizeof recon_reads / sizeof recon_reads[0],
        .emits = recon_facts,
        .n_emits = sizeof recon_facts / sizeof recon_facts[0],
        .max_emit = RECON_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "recon",
    },
};

const club_module_t recon_module = {
    .name = "recon",
    .types = recon_types,
    .n_types = sizeof(recon_types) / sizeof(recon_types[0]),
    .folds = recon_folds,
    .n_folds = sizeof recon_folds / sizeof recon_folds[0],
    .reactors = recon_reactors,
    .n_reactors = sizeof recon_reactors / sizeof recon_reactors[0],
};
