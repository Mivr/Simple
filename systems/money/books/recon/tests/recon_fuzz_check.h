#ifndef SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_FUZZ_CHECK_H
#define SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_FUZZ_CHECK_H

#include <stdbool.h>

#include "systems/money/books/recon/tests/recon_model.h"
#include "systems/money/books/recon/tests/recon_world.h"

void recon_fuzz_require(bool holds);
bool fuzz_build_world(uint8_t flags, model_view *view);
void fuzz_compare(const model_book *model);

#endif
