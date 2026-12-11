#include "tools/parity/cases/monthend/mecase_cases.h"

#include <string.h>

#include "tools/parity/cases/monthend/case_argument_errors.h"
#include "tools/parity/cases/monthend/case_classes_and_pnl.h"
#include "tools/parity/cases/monthend/case_close_and_export.h"
#include "tools/parity/cases/monthend/case_close_november.h"
#include "tools/parity/cases/monthend/case_close_refusals.h"
#include "tools/parity/cases/monthend/case_devices_and_reports.h"
#include "tools/parity/cases/monthend/case_empty_months.h"
#include "tools/parity/cases/monthend/case_tools_and_initialize.h"

const mecase_def mecase_cases[] = {
    {"empty", MECASE_EMPTY, MECASE_FROM_FILE, MECASE_COMPARE_STEPS,
     mecase_case_empty_months, &mecase_case_empty_months_len, NULL, "-empty"},
    {"empty", MECASE_EMPTY, MECASE_FROM_FILE, MECASE_COMPARE_TOOLS_LIST,
     mecase_case_tools_and_initialize, &mecase_case_tools_and_initialize_len, NULL, "-empty"},
    {"args", MECASE_EMPTY, MECASE_FROM_FILE, MECASE_COMPARE_STEPS,
     mecase_case_argument_errors, &mecase_case_argument_errors_len, NULL, "-empty"},
    {"flow_devices", MECASE_LEDGER, MECASE_FROM_FILE, MECASE_COMPARE_STEPS,
     mecase_case_devices_and_reports, &mecase_case_devices_and_reports_len, NULL, "-ledger"},
    {"flow_classes", MECASE_LEDGER, MECASE_FROM_FILE, MECASE_COMPARE_STEPS,
     mecase_case_classes_and_pnl, &mecase_case_classes_and_pnl_len, NULL, "-ledger"},
    {"flow_close", MECASE_LEDGER, MECASE_FROM_FILE, MECASE_COMPARE_STEPS,
     mecase_case_close_and_export, &mecase_case_close_and_export_len, NULL, "-ledger"},
    {"flow_close", MECASE_LEDGER, MECASE_FROM_FILE, MECASE_COMPARE_STEPS,
     mecase_case_close_november, &mecase_case_close_november_len, NULL, "-ledger"},
    {"refused", MECASE_LEDGER, MECASE_FROM_FILE, MECASE_COMPARE_STEPS,
     mecase_case_close_refusals, &mecase_case_close_refusals_len, NULL, "-ledger"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.status", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.confirm", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.devices", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.set_device", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.submit_fiscal_report", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.fiscal", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.set_supplier_class", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.pnl", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.export", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.close", "-empty"},
    {"sweep_empty", MECASE_EMPTY, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.reopen", "-empty"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.status", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.confirm", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.devices", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.set_device", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.submit_fiscal_report", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.fiscal", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.set_supplier_class", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.pnl", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.export", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.close", "-typical"},
    {"sweep_typical", MECASE_TYPICAL, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.reopen", "-typical"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.status", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.confirm", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.devices", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.set_device", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.submit_fiscal_report", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.fiscal", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.set_supplier_class", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.pnl", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.export", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.close", "-ledger"},
    {"sweep_ledger", MECASE_LEDGER, MECASE_FROM_SWEEP, MECASE_COMPARE_STEPS,
     NULL, NULL, "monthend.reopen", "-ledger"},
};

const size_t mecase_case_count = sizeof mecase_cases / sizeof mecase_cases[0];

static const char *const group_names[] = {
    "empty",
    "args",
    "flow_devices",
    "flow_classes",
    "flow_close",
    "refused",
    "sweep_empty",
    "sweep_typical",
    "sweep_ledger",
};

bool mecase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
