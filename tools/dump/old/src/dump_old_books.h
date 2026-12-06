#ifndef DUMP_OLD_SRC_BOOKS_H
#define DUMP_OLD_SRC_BOOKS_H

#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/recon/recon.h"
#include "tools/dump/old/dump_old.h"

void dump_old_books_bank(dump_old_writer *writer, const bankbook_slice_t *slice);
void dump_old_books_recon(dump_old_writer *writer, const recon_slice_t *slice);
#endif
