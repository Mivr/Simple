#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum {
    HOUR_S = 3600,
    FIRST_HOUR = 21,
    SLOT_S = 150,
    ROWS_PER_NIGHT = 142,
    OPEN_EVERY = 20,
    OPEN_AT = 7,
    SWAP_EVERY = 10,
    SWAP_AT = 3,
    VOID_NIGHT = IJ_WEEK_NIGHTS - 1,
    VOID_HOUR = 22,
    FIVE_DIGITS = 100000,
    TIP_EVERY = 4,
    TIP_CENTS = 120,
    BAR_REGISTER = 21
};

static int64_t local_time(int32_t day, int64_t second) {
    return eutime_local_to_utc(day, (int32_t)second, CLUB_UTC_OFFSET_S);
}

static int64_t slot_time(int32_t night, uint32_t position) {
    int64_t second = FIRST_HOUR * HOUR_S + (int64_t)position * SLOT_S;
    int32_t day = IJ_FIRST_DAY + night;
    if (second >= IJ_DAY_S) return local_time(day + 1, second - IJ_DAY_S);
    return local_time(day, second);
}

static void put_line(ij_receipt_t *receipt, const char *inv, int32_t cents) {
    ij_line_t *line = &receipt->lines[receipt->n_lines++];
    memcpy(line->inv, inv, strlen(inv));
    line->quantity5 = FIVE_DIGITS;
    line->price5 = (int64_t)cents * 1000;
}

static void put_money(ij_receipt_t *receipt, uint32_t serial) {
    int32_t goods = (int32_t)(400 + (serial * 89) % 3000);
    int32_t tip = serial % TIP_EVERY == 1 ? TIP_CENTS : 0;
    put_line(receipt, "INV-0002", goods);
    if (tip > 0) put_line(receipt, "TIP-1", tip);
    receipt->pays[0].pay_type = serial % 3 == 0 ? IJ_CASH_TYPE : IJ_CARD_TYPE;
    receipt->pays[0].cents = goods + tip;
    receipt->n_pays = 1;
}

ij_receipt_t *ij_add_receipt(uint32_t ident, uint8_t status, int64_t create_utc, int64_t complete_utc) {
    ij_receipt_t *receipt;
    if (ij_pos.n_receipts >= IJ_RECEIPTS_CAP) return NULL;
    receipt = &ij_pos.receipts[ij_pos.n_receipts++];
    memset(receipt, 0, sizeof *receipt);
    receipt->ident = ident;
    receipt->status = status;
    receipt->register_id = ident % 3 == 0 ? IJ_DOOR_REGISTER : BAR_REGISTER;
    receipt->create_utc = create_utc;
    receipt->complete_utc = status == IJ_OP_NORMAL ? complete_utc : 0;
    if (status != IJ_OP_DELETED) put_money(receipt, ident);
    return receipt;
}

static bool open_position(uint32_t position) { return position % OPEN_EVERY == OPEN_AT; }

static uint32_t out_of_order(uint32_t position) {
    if (position % SWAP_EVERY == SWAP_AT && !open_position(position + 1)) return position + 1;
    if (position % SWAP_EVERY == SWAP_AT + 1 && !open_position(position - 1)) return position - 1;
    return position;
}

static void seed_night(int32_t night, uint32_t *ident) {
    for (uint32_t position = 0; position < ROWS_PER_NIGHT; position++) {
        int64_t done = slot_time(night, out_of_order(position));
        uint8_t status = open_position(position) ? IJ_OP_OPEN : IJ_OP_NORMAL;
        (void)ij_add_receipt((*ident)++, status, slot_time(night, position) - SLOT_S, done);
    }
}

void ij_seed_week(void) {
    uint32_t ident = IJ_WEEK_FIRST_RECEIPT;
    int64_t void_at = local_time(IJ_FIRST_DAY + VOID_NIGHT, VOID_HOUR * HOUR_S);
    ij_seed();
    ij_pos.n_receipts = 0;
    for (int32_t night = 0; night < IJ_WEEK_NIGHTS; night++) seed_night(night, &ident);
    for (uint32_t index = 0; index < IJ_WEEK_VOIDS; index++) {
        (void)ij_add_receipt(ident++, IJ_OP_DELETED, void_at + index * SLOT_S, 0);
    }
}

int64_t ij_night_end(int32_t night) { return eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S); }

size_t ij_receipts_with(uint8_t status) {
    size_t count = 0;
    for (size_t index = 0; index < ij_pos.n_receipts; index++) count += ij_pos.receipts[index].status == status;
    return count;
}
