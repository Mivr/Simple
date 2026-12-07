#include <string.h>

#include "tools/parity/cases/notifications/ntcase_goldens.h"
#include "tools/parity/cases/notifications/golden_empty.h"
#include "tools/parity/cases/notifications/golden_sweep_empty.h"
#include "tools/parity/cases/notifications/golden_sweep_typical.h"
#include "tools/parity/cases/notifications/golden_sweep_story.h"
#include "tools/parity/cases/notifications/golden_sweep_full.h"
#include "tools/parity/cases/notifications/golden_story_lists.h"
#include "tools/parity/cases/notifications/golden_story_marks.h"
#include "tools/parity/cases/notifications/golden_story_args.h"
#include "tools/parity/cases/notifications/golden_many.h"
#include "tools/parity/cases/notifications/golden_labour.h"
#include "tools/parity/cases/notifications/golden_day.h"
#include "tools/parity/cases/notifications/golden_held.h"

typedef struct golden_row {
    const char *group;
    const unsigned char *bytes;
    const size_t *length;
} golden_row;

static const golden_row rows[] = {
    {"empty", ntcase_golden_empty, &ntcase_golden_empty_len},
    {"sweep_empty", ntcase_golden_sweep_empty, &ntcase_golden_sweep_empty_len},
    {"sweep_typical", ntcase_golden_sweep_typical, &ntcase_golden_sweep_typical_len},
    {"sweep_story", ntcase_golden_sweep_story, &ntcase_golden_sweep_story_len},
    {"sweep_full", ntcase_golden_sweep_full, &ntcase_golden_sweep_full_len},
    {"story_lists", ntcase_golden_story_lists, &ntcase_golden_story_lists_len},
    {"story_marks", ntcase_golden_story_marks, &ntcase_golden_story_marks_len},
    {"story_args", ntcase_golden_story_args, &ntcase_golden_story_args_len},
    {"many", ntcase_golden_many, &ntcase_golden_many_len},
    {"labour", ntcase_golden_labour, &ntcase_golden_labour_len},
    {"day", ntcase_golden_day, &ntcase_golden_day_len},
    {"held", ntcase_golden_held, &ntcase_golden_held_len},
};

bool ntcase_golden_of(const char *group, core_str_t *bundle) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].group, group) == 0) {
            *bundle = (core_str_t){(const char *)rows[index].bytes, *rows[index].length};
            return true;
        }
    }
    return false;
}
