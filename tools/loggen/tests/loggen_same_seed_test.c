#include <string.h>

#include "ctest/ctest.h"
#include "tools/loggen/loggen.h"
#include "tools/loggen/tests/loggenkit.h"

enum { IMAGE_BYTES = 4194304, TEXT_BYTES = 262144 };

static unsigned char first_image[IMAGE_BYTES];
static unsigned char second_image[IMAGE_BYTES];

static size_t chain_image(uint64_t seed, uint32_t days, unsigned char *image) {
    loggen_config config = {seed, days, LOGGEN_NORMAL, LOGGEN_ALL_STAGES};
    loggenkit_summary summary;
    if (!loggenkit_fresh() || !loggenkit_run_chain(&config, &summary)) {
        return 0;
    }
    return loggenkit_log_image(image, IMAGE_BYTES);
}

static void t_same_seed_same_log(ctest_t *test) {
    size_t first = chain_image(11, 1, first_image);
    size_t second = chain_image(11, 1, second_image);
    CHECK(test, first > 450000u);
    CHECK_EQ_U64(test, first, second);
    CHECK(test, memcmp(first_image, second_image, first) == 0);
}

CTEST_SUITE("loggen_same_seed", {"same_seed_same_log", t_same_seed_same_log})
