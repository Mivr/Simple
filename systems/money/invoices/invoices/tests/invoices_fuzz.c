#include <stddef.h>
#include <stdint.h>

#include "systems/money/invoices/invoices/tests/invoices_check.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) { return invoices_check_input(data, size); }
