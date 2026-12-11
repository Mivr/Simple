#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "tools/parity/cases/icash/iccase_windows.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t lines_in(core_str_t text) {
    uint32_t lines = text.len > 0 ? 1u : 0u;
    for (size_t index = 0; index < text.len; index++) lines += text.ptr[index] == '\n' ? 1u : 0u;
    return lines;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    iccase_windows windows;
    iccase_windows again;
    iccase_windows_check(text, &windows);
    iccase_windows_check(text, &again);
    require(windows.listings == again.listings && windows.pairs == again.pairs);
    require(windows.gaps == again.gaps && windows.unread == again.unread);
    require(windows.listings <= lines_in(text));
    require(windows.pairs + windows.unread <= windows.listings);
    require(windows.gaps <= windows.pairs);
    iccase_windows_check(text, NULL);
    return 0;
}
