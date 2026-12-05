#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/tests/books_fuzz_checks.h"
#include "tools/convert/books/tests/books_fuzz_gen.h"
#include "tools/convert/books/tests/books_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    convert_report report;
    convert_rc result;
    bool preset;
    bool full;
    fuzz_require(kit_reset());
    preset = fuzz_preset(data, size);
    fuzz_generate(data, size);
    full = fuzz_full_path(data, size);
    result = full ? kit_convert(&report) : kit_direct_convert(&report);
    fuzz_check_result(result, &report, preset);
    if (result != CONVERT_OK) return 0;
    fuzz_require(full ? kit_read() > 0 : kit_direct_read() >= 0);
    fuzz_check_records(fuzz_generated.raw_used);
    return 0;
}
