#include <string.h>

#include "tools/parity/cases/sync/sycase_goldens.h"
#include "tools/parity/cases/sync/golden_arguments.h"
#include "tools/parity/cases/sync/golden_now_all.h"
#include "tools/parity/cases/sync/golden_now_pos.h"
#include "tools/parity/cases/sync/golden_status_all.h"

typedef struct golden_row {
    const char *name;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"arguments", sycase_golden_arguments, &sycase_golden_arguments_len},
    {"now_all", sycase_golden_now_all, &sycase_golden_now_all_len},
    {"now_pos", sycase_golden_now_pos, &sycase_golden_now_pos_len},
    {"status_all", sycase_golden_status_all, &sycase_golden_status_all_len},
};

bool sycase_golden_of(const char *name, core_str_t *golden) {
    for (size_t index = 0; name != NULL && golden != NULL && index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].name, name) != 0) continue;
        *golden = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
        return true;
    }
    return false;
}
