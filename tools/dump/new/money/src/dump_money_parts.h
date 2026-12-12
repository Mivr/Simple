#ifndef TOOLS_DUMP_NEW_MONEY_SRC_DUMP_MONEY_PARTS_H
#define TOOLS_DUMP_NEW_MONEY_SRC_DUMP_MONEY_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/dump/new/money/dump_money.h"

typedef struct dump_money_walk {
    const void *base;
    size_t stride;
    size_t count;
    bool (*used)(const void *item);
    int (*order)(const void *left, const void *right);
} dump_money_walk;

const void *dump_money_walk_next(const dump_money_walk *walk, const void *previous);
int dump_money_order_unsigned(uint64_t left, uint64_t right);
int dump_money_order_signed(int64_t left, int64_t right);
size_t dump_money_clamp(uint32_t count, size_t capacity);
core_str_t dump_money_bounded(const char *text, uint32_t length, size_t capacity);

void dump_money_sales(dump_new_writer *writer);
void dump_money_cash(dump_new_writer *writer);
void dump_money_pos(dump_new_writer *writer);
void dump_money_bank(dump_new_writer *writer);
void dump_money_requests(dump_new_writer *writer);
void dump_money_invoices(dump_new_writer *writer);
void dump_money_bankbook(dump_new_writer *writer);
void dump_money_recon(dump_new_writer *writer);
void dump_money_fiscal(dump_new_writer *writer);
void dump_money_monthend(dump_new_writer *writer);
void dump_money_raises(dump_new_writer *writer);
void dump_money_monthcheck(dump_new_writer *writer);
void dump_money_monthchange(dump_new_writer *writer);
void dump_money_copy(dump_new_writer *writer);

#endif
