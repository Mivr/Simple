#include "systems/club/books/bankbook/bankbook.h"

#include "systems/club/books/monthend/monthend.h"

const ev_type_t bankbook_types[] = {
    {BANKBOOK_PUT_ACCOUNT, BANKBOOK_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(bankbook_account_t), "bankbook.put_account"},
    {BANKBOOK_PUT_STATEMENT, BANKBOOK_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(bankbook_statement_t),
     "bankbook.put_statement"},
    {BANKBOOK_PUT_LINE, BANKBOOK_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(bankbook_line_t), "bankbook.put_line"},
    {BANKBOOK_PUT_TEXT, BANKBOOK_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(textparts_part_t), "bankbook.put_text"},
    {BANKBOOK_VOID, BANKBOOK_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(bankbook_void_t), "bankbook.void"},
    {BANKBOOK_ACCOUNT_SET, BANKBOOK_TYPE_VERSION, EV_DURABLE, 0, sizeof(bankbook_account_t), "bankbook.account_set"},
    {BANKBOOK_STATEMENT_SET, BANKBOOK_TYPE_VERSION, EV_DURABLE, 0, sizeof(bankbook_statement_t),
     "bankbook.statement_set"},
    {BANKBOOK_LINE_SET, BANKBOOK_TYPE_VERSION, EV_DURABLE, 0, sizeof(bankbook_line_t), "bankbook.line_set"},
    {BANKBOOK_TEXT_SET, BANKBOOK_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "bankbook.text_set"},
    {BANKBOOK_REJECTED, BANKBOOK_TYPE_VERSION, EV_DURABLE, 0, sizeof(bankbook_rejected_t), "bankbook.rejected"},
    {BANKBOOK_VOIDED, BANKBOOK_TYPE_VERSION, EV_DURABLE, 0, sizeof(bankbook_void_t), "bankbook.voided"},
};

const size_t bankbook_n_types = sizeof(bankbook_types) / sizeof(bankbook_types[0]);

_Static_assert(sizeof(bankbook_types) / sizeof(bankbook_types[0]) == 11, "five commands and six facts");
_Static_assert(MONTHEND_ACCOUNT_SUBJECT_MAX == BANKBOOK_ACCOUNTS_CAP, "a waiver subject is an account id");

static const uint16_t bankbook_commands[] = {
    BANKBOOK_PUT_ACCOUNT, BANKBOOK_PUT_STATEMENT, BANKBOOK_PUT_LINE, BANKBOOK_PUT_TEXT, BANKBOOK_VOID,
};

static const uint16_t bankbook_facts[] = {
    BANKBOOK_ACCOUNT_SET, BANKBOOK_STATEMENT_SET, BANKBOOK_LINE_SET,
    BANKBOOK_TEXT_SET,    BANKBOOK_REJECTED,      BANKBOOK_VOIDED,
};

static const uint8_t bankbook_reads[] = {BANKBOOK_SLICE, MONTHEND_SLICE};

static const club_fold_t bankbook_folds[] = {
    {
        .slice = BANKBOOK_SLICE,
        .bytes = sizeof(bankbook_slice_t),
        .fn = bankbook_fold,
        .in = bankbook_facts,
        .n_in = sizeof bankbook_facts / sizeof bankbook_facts[0],
        .name = "bankbook",
    },
};

static const club_reactor_t bankbook_reactors[] = {
    {
        .fn = bankbook_react,
        .in = bankbook_commands,
        .n_in = sizeof bankbook_commands / sizeof bankbook_commands[0],
        .reads = bankbook_reads,
        .n_reads = sizeof bankbook_reads / sizeof bankbook_reads[0],
        .emits = bankbook_facts,
        .n_emits = sizeof bankbook_facts / sizeof bankbook_facts[0],
        .max_emit = BANKBOOK_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "bankbook",
    },
};

const club_module_t bankbook_module = {
    .name = "bankbook",
    .types = bankbook_types,
    .n_types = sizeof(bankbook_types) / sizeof(bankbook_types[0]),
    .folds = bankbook_folds,
    .n_folds = sizeof bankbook_folds / sizeof bankbook_folds[0],
    .reactors = bankbook_reactors,
    .n_reactors = sizeof bankbook_reactors / sizeof bankbook_reactors[0],
};
