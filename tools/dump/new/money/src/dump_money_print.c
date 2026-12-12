#include "tools/dump/new/money/src/dump_money_parts.h"

void dump_money_print(dump_new_writer *writer) {
    dump_money_sales(writer);
    dump_money_cash(writer);
    dump_money_pos(writer);
    dump_money_bank(writer);
    dump_money_requests(writer);
    dump_money_invoices(writer);
    dump_money_bankbook(writer);
    dump_money_recon(writer);
    dump_money_fiscal(writer);
    dump_money_monthend(writer);
    dump_money_raises(writer);
    dump_money_monthcheck(writer);
    dump_money_monthchange(writer);
    dump_money_copy(writer);
}
