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
    int count;
    convert_books_fuzz_require(convert_books_kit_reset());
    convert_books_kit_use_group(KIT_FUZZ_GROUP_BYTES);
    preset = fuzz_preset(data, size);
    fuzz_generate(data, size);
    full = convert_books_fuzz_full_path(data, size);
    result = full ? convert_books_kit_convert(&report) : kit_direct_convert(&report);
    convert_books_fuzz_check_result(result, &report, preset);
    if (result != CONVERT_OK) return 0;
    count = full ? convert_books_kit_read() : kit_direct_read();
    convert_books_fuzz_require(full ? count > 0 : count >= 0);
    convert_books_fuzz_require(convert_books_kit_fuzz_fits(&report, count));
    convert_books_fuzz_check_records(fuzz_generated.raw_used);
    return 0;
}
