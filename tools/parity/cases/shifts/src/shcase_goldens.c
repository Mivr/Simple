#include <string.h>

#include "tools/parity/cases/shifts/shcase_goldens.h"
#include "tools/parity/cases/shifts/golden_empty.h"
#include "tools/parity/cases/shifts/golden_sweep_empty.h"
#include "tools/parity/cases/shifts/golden_sweep_typical.h"
#include "tools/parity/cases/shifts/golden_sweep_scene.h"
#include "tools/parity/cases/shifts/golden_scene_add.h"
#include "tools/parity/cases/shifts/golden_scene_assign.h"
#include "tools/parity/cases/shifts/golden_scene_repeat.h"
#include "tools/parity/cases/shifts/golden_scene_defaults.h"
#include "tools/parity/cases/shifts/golden_scene_views.h"
#include "tools/parity/cases/shifts/golden_scene_setup.h"
#include "tools/parity/cases/shifts/golden_scene_args.h"
#include "tools/parity/cases/shifts/golden_sweep_full_a.h"
#include "tools/parity/cases/shifts/golden_sweep_full_b.h"
#include "tools/parity/cases/shifts/golden_sweep_full_c.h"
#include "tools/parity/cases/shifts/golden_sweep_full_d.h"
#include "tools/parity/cases/shifts/golden_sweep_full_e.h"
#include "tools/parity/cases/shifts/golden_orphan.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", shcase_golden_empty, &shcase_golden_empty_len},
    {"sweep_empty", shcase_golden_sweep_empty, &shcase_golden_sweep_empty_len},
    {"sweep_typical", shcase_golden_sweep_typical, &shcase_golden_sweep_typical_len},
    {"sweep_scene", shcase_golden_sweep_scene, &shcase_golden_sweep_scene_len},
    {"scene_add", shcase_golden_scene_add, &shcase_golden_scene_add_len},
    {"scene_assign", shcase_golden_scene_assign, &shcase_golden_scene_assign_len},
    {"scene_repeat", shcase_golden_scene_repeat, &shcase_golden_scene_repeat_len},
    {"scene_defaults", shcase_golden_scene_defaults, &shcase_golden_scene_defaults_len},
    {"scene_views", shcase_golden_scene_views, &shcase_golden_scene_views_len},
    {"scene_setup", shcase_golden_scene_setup, &shcase_golden_scene_setup_len},
    {"scene_args", shcase_golden_scene_args, &shcase_golden_scene_args_len},
    {"sweep_full_a", shcase_golden_sweep_full_a, &shcase_golden_sweep_full_a_len},
    {"sweep_full_b", shcase_golden_sweep_full_b, &shcase_golden_sweep_full_b_len},
    {"sweep_full_c", shcase_golden_sweep_full_c, &shcase_golden_sweep_full_c_len},
    {"sweep_full_d", shcase_golden_sweep_full_d, &shcase_golden_sweep_full_d_len},
    {"sweep_full_e", shcase_golden_sweep_full_e, &shcase_golden_sweep_full_e_len},
    {"orphan", shcase_golden_orphan, &shcase_golden_orphan_len},
};

bool shcase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
