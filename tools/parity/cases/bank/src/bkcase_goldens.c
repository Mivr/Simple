#include <string.h>

#include "tools/parity/cases/bank/bkcase_goldens.h"
#include "tools/parity/cases/bank/golden_empty.h"
#include "tools/parity/cases/bank/golden_bare.h"
#include "tools/parity/cases/bank/golden_sweep_empty.h"
#include "tools/parity/cases/bank/golden_sweep_typical.h"
#include "tools/parity/cases/bank/golden_sweep_story.h"
#include "tools/parity/cases/bank/golden_sweep_full.h"
#include "tools/parity/cases/bank/golden_card.h"
#include "tools/parity/cases/bank/golden_card_paging.h"
#include "tools/parity/cases/bank/golden_wallet.h"
#include "tools/parity/cases/bank/golden_many.h"
#include "tools/parity/cases/bank/golden_requests_close.h"
#include "tools/parity/cases/bank/golden_requests_long.h"
#include "tools/parity/cases/bank/golden_requests_invoices.h"
#include "tools/parity/cases/bank/golden_args.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", bkcase_golden_empty, &bkcase_golden_empty_len},
    {"bare", bkcase_golden_bare, &bkcase_golden_bare_len},
    {"sweep_empty", bkcase_golden_sweep_empty, &bkcase_golden_sweep_empty_len},
    {"sweep_typical", bkcase_golden_sweep_typical, &bkcase_golden_sweep_typical_len},
    {"sweep_story", bkcase_golden_sweep_story, &bkcase_golden_sweep_story_len},
    {"sweep_full", bkcase_golden_sweep_full, &bkcase_golden_sweep_full_len},
    {"card", bkcase_golden_card, &bkcase_golden_card_len},
    {"card_paging", bkcase_golden_card_paging, &bkcase_golden_card_paging_len},
    {"wallet", bkcase_golden_wallet, &bkcase_golden_wallet_len},
    {"many", bkcase_golden_many, &bkcase_golden_many_len},
    {"requests_close", bkcase_golden_requests_close, &bkcase_golden_requests_close_len},
    {"requests_long", bkcase_golden_requests_long, &bkcase_golden_requests_long_len},
    {"requests_invoices", bkcase_golden_requests_invoices, &bkcase_golden_requests_invoices_len},
    {"args", bkcase_golden_args, &bkcase_golden_args_len},
};

bool bkcase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
