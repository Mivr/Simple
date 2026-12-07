#include <string.h>

#include "tools/parity/cases/cash/cscase_goldens.h"
#include "tools/parity/cases/cash/golden_empty.h"
#include "tools/parity/cases/cash/golden_sweep_empty.h"
#include "tools/parity/cases/cash/golden_sweep_typical.h"
#include "tools/parity/cases/cash/golden_sweep_full_lists.h"
#include "tools/parity/cases/cash/golden_sweep_full_sums.h"
#include "tools/parity/cases/cash/golden_sweep_full_entries.h"
#include "tools/parity/cases/cash/golden_sweep_full_counts.h"
#include "tools/parity/cases/cash/golden_sweep_ledger.h"
#include "tools/parity/cases/cash/golden_writes.h"
#include "tools/parity/cases/cash/golden_page.h"
#include "tools/parity/cases/cash/golden_reads.h"
#include "tools/parity/cases/cash/golden_till.h"
#include "tools/parity/cases/cash/golden_args.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", cscase_golden_empty, &cscase_golden_empty_len},
    {"sweep_empty", cscase_golden_sweep_empty, &cscase_golden_sweep_empty_len},
    {"sweep_typical", cscase_golden_sweep_typical, &cscase_golden_sweep_typical_len},
    {"sweep_full_lists", cscase_golden_sweep_full_lists, &cscase_golden_sweep_full_lists_len},
    {"sweep_full_sums", cscase_golden_sweep_full_sums, &cscase_golden_sweep_full_sums_len},
    {"sweep_full_entries", cscase_golden_sweep_full_entries, &cscase_golden_sweep_full_entries_len},
    {"sweep_full_counts", cscase_golden_sweep_full_counts, &cscase_golden_sweep_full_counts_len},
    {"sweep_ledger", cscase_golden_sweep_ledger, &cscase_golden_sweep_ledger_len},
    {"writes", cscase_golden_writes, &cscase_golden_writes_len},
    {"page", cscase_golden_page, &cscase_golden_page_len},
    {"reads", cscase_golden_reads, &cscase_golden_reads_len},
    {"till", cscase_golden_till, &cscase_golden_till_len},
    {"args", cscase_golden_args, &cscase_golden_args_len},
};

bool cscase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
