#ifndef TOOLS_LAKE_PRINT_TESTS_LAKESIM_H
#define TOOLS_LAKE_PRINT_TESTS_LAKESIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/lake/print/lakeprint.h"
#include "tools/lake/print/tests/lakekit.h"

enum { LAKESIM_OUTPUT_BYTES = 1 << 20 };

typedef struct lakesim_row {
    lakekit_spec row;
    const lakekit_spec *origin;
} lakesim_row;

typedef struct lakesim_view {
    const lakesim_row *rows;
    uint32_t count;
    uint64_t group_end;
    uint64_t group_number;
    const uint64_t *seqs;
    uint32_t systems;
} lakesim_view;

bool lakesim_start(void);
bool lakesim_reopen(uint64_t seed);
simfs_t *lakesim_fs(void);
core_str_t lakesim_name(void);
bool lakesim_use_marks(const char *text);
lakeprint_marks *lakesim_marks(void);
lakeprint_rc lakesim_print(void);
lakeprint_rc lakesim_print_with(const lakeprint_args *args);
lakeprint_args lakesim_args(void);
void lakesim_fail_output_after(size_t bytes);
const char *lakesim_output(void);
size_t lakesim_output_length(void);
void lakesim_expect_reset(void);
bool lakesim_expect_row(const lakekit_spec *row, const lakekit_spec *origin);
bool lakesim_expect_marks(uint64_t group_end, uint64_t group_number);
bool lakesim_expect_system(uint16_t system, uint64_t seq);
bool lakesim_output_is_expected(void);
bool lakesim_printed(const lakesim_view *view);
uint32_t lakesim_crc_at(uint64_t offset);
bool lakesim_exists(const char *name);
bool lakesim_remove(void);
bool lakesim_file_bytes(unsigned char *into, size_t cap, size_t *length);

#endif
