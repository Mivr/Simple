#include <string.h>

#include "tools/parity/cases/viva/vvcase_goldens.h"
#include "tools/parity/cases/viva/golden_limited.h"
#include "tools/parity/cases/viva/golden_pull_cold.h"
#include "tools/parity/cases/viva/golden_refused.h"
#include "tools/parity/cases/viva/golden_restart_want.h"
#include "tools/parity/cases/viva/golden_sales_next.h"
#include "tools/parity/cases/viva/golden_token_again.h"
#include "tools/parity/cases/viva/golden_token_restart.h"

typedef struct golden_row {
    const char *name;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"limited", vvcase_golden_limited, &vvcase_golden_limited_len},
    {"pull_cold", vvcase_golden_pull_cold, &vvcase_golden_pull_cold_len},
    {"refused", vvcase_golden_refused, &vvcase_golden_refused_len},
    {"restart_want", vvcase_golden_restart_want, &vvcase_golden_restart_want_len},
    {"sales_next", vvcase_golden_sales_next, &vvcase_golden_sales_next_len},
    {"token_again", vvcase_golden_token_again, &vvcase_golden_token_again_len},
    {"token_restart", vvcase_golden_token_restart, &vvcase_golden_token_restart_len},
};

bool vvcase_golden_of(const char *name, core_str_t *golden) {
    for (size_t index = 0; name != NULL && golden != NULL && index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].name, name) != 0) continue;
        *golden = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
        return true;
    }
    return false;
}
