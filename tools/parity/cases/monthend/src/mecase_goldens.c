#include <string.h>

#include "tools/parity/cases/monthend/mecase_goldens.h"
#include "tools/parity/cases/monthend/golden_empty.h"
#include "tools/parity/cases/monthend/golden_args.h"
#include "tools/parity/cases/monthend/golden_flow_devices.h"
#include "tools/parity/cases/monthend/golden_flow_classes.h"
#include "tools/parity/cases/monthend/golden_flow_close.h"
#include "tools/parity/cases/monthend/golden_refused.h"
#include "tools/parity/cases/monthend/golden_sweep_empty.h"
#include "tools/parity/cases/monthend/golden_sweep_typical.h"
#include "tools/parity/cases/monthend/golden_sweep_ledger.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", mecase_golden_empty, &mecase_golden_empty_len},
    {"args", mecase_golden_args, &mecase_golden_args_len},
    {"flow_devices", mecase_golden_flow_devices, &mecase_golden_flow_devices_len},
    {"flow_classes", mecase_golden_flow_classes, &mecase_golden_flow_classes_len},
    {"flow_close", mecase_golden_flow_close, &mecase_golden_flow_close_len},
    {"refused", mecase_golden_refused, &mecase_golden_refused_len},
    {"sweep_empty", mecase_golden_sweep_empty, &mecase_golden_sweep_empty_len},
    {"sweep_typical", mecase_golden_sweep_typical, &mecase_golden_sweep_typical_len},
    {"sweep_ledger", mecase_golden_sweep_ledger, &mecase_golden_sweep_ledger_len},
};

bool mecase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
