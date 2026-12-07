#include "tools/parity/cases/books/bocase_cases.h"

#include <string.h>

#include "tools/parity/cases/books/case_smoke.h"

const bocase_def bocase_cases[] = {
    {"smoke", BOCASE_EMPTY, BOCASE_FROM_FILE, BOCASE_COMPARE_STEPS,
     bocase_case_smoke, &bocase_case_smoke_len, NULL, "-empty"},
};

const size_t bocase_case_count = sizeof bocase_cases / sizeof bocase_cases[0];

static const char *const group_names[] = {
    "smoke",
};

bool bocase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
