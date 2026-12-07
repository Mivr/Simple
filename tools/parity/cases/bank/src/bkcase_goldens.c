#include <string.h>

#include "tools/parity/cases/bank/bkcase_goldens.h"
#include "tools/parity/cases/bank/golden_empty.h"
#include "tools/parity/cases/bank/golden_bare.h"
#include "tools/parity/cases/bank/golden_sweep_empty_a.h"
#include "tools/parity/cases/bank/golden_sweep_empty_b.h"
#include "tools/parity/cases/bank/golden_sweep_typical_a.h"
#include "tools/parity/cases/bank/golden_sweep_typical_b.h"
#include "tools/parity/cases/bank/golden_sweep_story_a.h"
#include "tools/parity/cases/bank/golden_sweep_story_b.h"
#include "tools/parity/cases/bank/golden_sweep_full_a.h"
#include "tools/parity/cases/bank/golden_sweep_full_b.h"
#include "tools/parity/cases/bank/golden_sweep_full_c.h"
#include "tools/parity/cases/bank/golden_card.h"
#include "tools/parity/cases/bank/golden_card_paging.h"
#include "tools/parity/cases/bank/golden_wallet.h"
#include "tools/parity/cases/bank/golden_many.h"
#include "tools/parity/cases/bank/golden_requests_close_a.h"
#include "tools/parity/cases/bank/golden_requests_close_b.h"
#include "tools/parity/cases/bank/golden_requests_long_a.h"
#include "tools/parity/cases/bank/golden_requests_long_b.h"
#include "tools/parity/cases/bank/golden_requests_invoices.h"
#include "tools/parity/cases/bank/golden_args_a.h"
#include "tools/parity/cases/bank/golden_args_b.h"
#include "tools/parity/cases/bank/golden_args_c.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", bkcase_golden_empty, &bkcase_golden_empty_len},
    {"bare", bkcase_golden_bare, &bkcase_golden_bare_len},
    {"sweep_empty_a", bkcase_golden_sweep_empty_a, &bkcase_golden_sweep_empty_a_len},
    {"sweep_empty_b", bkcase_golden_sweep_empty_b, &bkcase_golden_sweep_empty_b_len},
    {"sweep_typical_a", bkcase_golden_sweep_typical_a, &bkcase_golden_sweep_typical_a_len},
    {"sweep_typical_b", bkcase_golden_sweep_typical_b, &bkcase_golden_sweep_typical_b_len},
    {"sweep_story_a", bkcase_golden_sweep_story_a, &bkcase_golden_sweep_story_a_len},
    {"sweep_story_b", bkcase_golden_sweep_story_b, &bkcase_golden_sweep_story_b_len},
    {"sweep_full_a", bkcase_golden_sweep_full_a, &bkcase_golden_sweep_full_a_len},
    {"sweep_full_b", bkcase_golden_sweep_full_b, &bkcase_golden_sweep_full_b_len},
    {"sweep_full_c", bkcase_golden_sweep_full_c, &bkcase_golden_sweep_full_c_len},
    {"card", bkcase_golden_card, &bkcase_golden_card_len},
    {"card_paging", bkcase_golden_card_paging, &bkcase_golden_card_paging_len},
    {"wallet", bkcase_golden_wallet, &bkcase_golden_wallet_len},
    {"many", bkcase_golden_many, &bkcase_golden_many_len},
    {"requests_close_a", bkcase_golden_requests_close_a, &bkcase_golden_requests_close_a_len},
    {"requests_close_b", bkcase_golden_requests_close_b, &bkcase_golden_requests_close_b_len},
    {"requests_long_a", bkcase_golden_requests_long_a, &bkcase_golden_requests_long_a_len},
    {"requests_long_b", bkcase_golden_requests_long_b, &bkcase_golden_requests_long_b_len},
    {"requests_invoices", bkcase_golden_requests_invoices, &bkcase_golden_requests_invoices_len},
    {"args_a", bkcase_golden_args_a, &bkcase_golden_args_a_len},
    {"args_b", bkcase_golden_args_b, &bkcase_golden_args_b_len},
    {"args_c", bkcase_golden_args_c, &bkcase_golden_args_c_len},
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
