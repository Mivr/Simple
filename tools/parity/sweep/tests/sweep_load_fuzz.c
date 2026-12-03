#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/parity/case/case.h"
#include "tools/parity/sweep/sweep.h"

enum { ARENA_BYTES = 4194304, SEED_COUNT = 3, WHY_BYTES = 512, JOIN_BYTES = 2048 };

static const char *const seeds[SEED_COUNT] = {
    "{\"result\":{\"tools\":[{\"name\":\"t\",\"description\":\"- go (old): x. Arguments: a (required), b.\\n- stop (end): y. No arguments.\","
    "\"inputSchema\":{\"properties\":{\"action\":{\"enum\":[\"go\",\"stop\"]},\"a\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":9},"
    "\"b\":{\"type\":[\"string\",\"null\"],\"minLength\":1,\"maxLength\":5}}}}]}}",
    "{\"result\":{\"tools\":[{\"name\":\"t\",\"description\":\"- go (o): x. Arguments: a.\","
    "\"inputSchema\":{\"properties\":{\"action\":{\"enum\":[\"go\"]},\"a\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":3,"
    "\"items\":{\"type\":\"object\",\"required\":[\"p\"],\"properties\":{\"p\":{\"type\":\"number\",\"minimum\":0.01}}}}}}}]}}",
    "{\"result\":{\"tools\":[{\"name\":\"t\",\"description\":\"- go (o): x. Arguments: a.\","
    "\"inputSchema\":{\"properties\":{\"action\":{\"enum\":[\"go\"]},\"a\":{\"type\":\"string\",\"enum\":[\"q\"],"
    "\"minimum\":-9223372036854775808,\"maximum\":9223372036854775807}}}}]}}",
};

static _Alignas(16) char arena_room[ARENA_BYTES];
static char case_room[SWEEP_CASE_BYTES];
static char why_room[WHY_BYTES];
static case_file file;
static char joined[JOIN_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void check_case(const sweep_list_t *list, size_t index) {
    core_buf_t out;
    core_buf_t why;
    sweep_rc result;
    require(core_buf_init(&out, case_room, sizeof case_room));
    require(core_buf_init(&why, why_room, sizeof why_room));
    result = sweep_write_case(list, index, &out);
    require(result == SWEEP_OK || result == SWEEP_E_FULL);
    if (result == SWEEP_OK) {
        require(case_read(&file, core_buf_str(&out), &why) != CASE_E_ARG);
    }
}

static void check_list(const uint8_t *data, size_t size) {
    core_arena_t arena;
    sweep_list_t list;
    size_t index;
    require(core_arena_init(&arena, arena_room, sizeof arena_room));
    if (sweep_load(&list, &arena, (core_str_t){(const char *)data, size}) != SWEEP_OK) {
        return;
    }
    for (index = 0; index < sweep_action_count(&list) && index < 8u; index++) {
        check_case(&list, index);
    }
}

static size_t overlay(char *join, size_t seed, const uint8_t *data, size_t size) {
    size_t length = strlen(seeds[seed]);
    size_t cut = data[0] % (length + 1u);
    size_t room = length - cut;
    size_t copy = size - 1u < room ? size - 1u : room;
    memcpy(join, seeds[seed], length);
    memcpy(join + cut, data + 1, copy);
    return length;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t seed;
    check_list(data, size);
    for (seed = 0; seed < SEED_COUNT && size > 0; seed++) {
        check_list((const uint8_t *)joined, overlay(joined, seed, data, size));
    }
    return 0;
}
