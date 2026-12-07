#include <string.h>

#include "tools/parity/cases/people/people_cases.h"
#include "tools/parity/cases/people/people_goldens.h"
#include "tools/parity/cases/people/golden_identity.h"
#include "tools/parity/cases/people/golden_conformance.h"
#include "tools/parity/cases/people/golden_tool_add.h"
#include "tools/parity/cases/people/golden_tool_args.h"
#include "tools/parity/cases/people/golden_tool_list.h"
#include "tools/parity/cases/people/golden_tool_rest.h"
#include "tools/parity/cases/people/golden_sweep_list.h"
#include "tools/parity/cases/people/golden_sweep_add.h"
#include "tools/parity/cases/people/golden_sweep_update.h"
#include "tools/parity/cases/people/golden_sweep_remove.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[PEOPLE_GROUPS] = {
    {"identity", people_golden_identity, &people_golden_identity_len},
    {"conformance", people_golden_conformance, &people_golden_conformance_len},
    {"tool_add", people_golden_tool_add, &people_golden_tool_add_len},
    {"tool_args", people_golden_tool_args, &people_golden_tool_args_len},
    {"tool_list", people_golden_tool_list, &people_golden_tool_list_len},
    {"tool_rest", people_golden_tool_rest, &people_golden_tool_rest_len},
    {"sweep_list", people_golden_sweep_list, &people_golden_sweep_list_len},
    {"sweep_add", people_golden_sweep_add, &people_golden_sweep_add_len},
    {"sweep_update", people_golden_sweep_update, &people_golden_sweep_update_len},
    {"sweep_remove", people_golden_sweep_remove, &people_golden_sweep_remove_len},
};

bool people_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < PEOPLE_GROUPS; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
