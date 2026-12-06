#include <string.h>

#include "tools/parity/cases/labour/lbcase_goldens.h"
#include "tools/parity/cases/labour/golden_empty.h"
#include "tools/parity/cases/labour/golden_sweep_empty.h"
#include "tools/parity/cases/labour/golden_sweep_typical.h"
#include "tools/parity/cases/labour/golden_sweep_scene.h"
#include "tools/parity/cases/labour/golden_scene_args.h"
#include "tools/parity/cases/labour/golden_scene_contract.h"
#include "tools/parity/cases/labour/golden_scene_examples.h"
#include "tools/parity/cases/labour/golden_scene_schedule.h"
#include "tools/parity/cases/labour/golden_scene_report.h"
#include "tools/parity/cases/labour/golden_scene_coverage.h"
#include "tools/parity/cases/labour/golden_busy.h"
#include "tools/parity/cases/labour/golden_held.h"
#include "tools/parity/cases/labour/golden_sweep_full_a.h"
#include "tools/parity/cases/labour/golden_sweep_full_b.h"
#include "tools/parity/cases/labour/golden_sweep_full_c.h"
#include "tools/parity/cases/labour/golden_sweep_full_d.h"

typedef struct {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", lbcase_golden_empty, &lbcase_golden_empty_len},
    {"sweep_empty", lbcase_golden_sweep_empty, &lbcase_golden_sweep_empty_len},
    {"sweep_typical", lbcase_golden_sweep_typical, &lbcase_golden_sweep_typical_len},
    {"sweep_scene", lbcase_golden_sweep_scene, &lbcase_golden_sweep_scene_len},
    {"scene_args", lbcase_golden_scene_args, &lbcase_golden_scene_args_len},
    {"scene_contract", lbcase_golden_scene_contract, &lbcase_golden_scene_contract_len},
    {"scene_examples", lbcase_golden_scene_examples, &lbcase_golden_scene_examples_len},
    {"scene_schedule", lbcase_golden_scene_schedule, &lbcase_golden_scene_schedule_len},
    {"scene_report", lbcase_golden_scene_report, &lbcase_golden_scene_report_len},
    {"scene_coverage", lbcase_golden_scene_coverage, &lbcase_golden_scene_coverage_len},
    {"busy", lbcase_golden_busy, &lbcase_golden_busy_len},
    {"held", lbcase_golden_held, &lbcase_golden_held_len},
    {"sweep_full_a", lbcase_golden_sweep_full_a, &lbcase_golden_sweep_full_a_len},
    {"sweep_full_b", lbcase_golden_sweep_full_b, &lbcase_golden_sweep_full_b_len},
    {"sweep_full_c", lbcase_golden_sweep_full_c, &lbcase_golden_sweep_full_c_len},
    {"sweep_full_d", lbcase_golden_sweep_full_d, &lbcase_golden_sweep_full_d_len},
};

bool lbcase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
