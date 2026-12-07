#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/money/sales/sales.h"
#include "tools/parity/cases/bank/bkcase_facts.h"

enum {
    TERMINAL = 7001,
    SALE_MARK = 0xA5,
    PAIRED = 70,
    PAIR_STEP_S = 300,
    PAIR_GAP_S = 60,
    ODD_GAP_S = 1200,
    PLAIN_CENTS = 1280,
    ODD_CENTS = 1420,
    TIPPED = 64,
    LONG_SALES = 1025,
    FIT_SALES = 200,
    FIT_RECEIPTS = 600,
    MINUTE_S = 60
};

static cardpay_sale_t sale_of(uint32_t seed, int64_t utc, int32_t cents) {
    cardpay_sale_t sale;
    memset(&sale, 0, sizeof sale);
    club_id_from_u32(sale.sale_id, seed);
    sale.sale_id[8] = SALE_MARK;
    sale.ins_utc = utc;
    sale.night = eutime_night(utc, CLUB_UTC_OFFSET_S);
    sale.amount_cents = cents;
    sale.terminal = TERMINAL;
    sale.status = CARDPAY_STATUS_FINISHED;
    sale.type = CARDPAY_TYPE_CHARGE;
    sale.flags = CARDPAY_FLAG_TILL;
    return sale;
}

static bool put_sale(bkcase_target *target, const cardpay_sale_t *sale) {
    bkcase_target_group(target);
    return bkcase_target_put(target, CARDPAY_SALE_SET, sale, sizeof *sale);
}

static bool sale(bkcase_target *target, uint32_t seed, int64_t utc, int32_t cents) {
    cardpay_sale_t made = sale_of(seed, utc, cents);
    return put_sale(target, &made);
}

typedef struct receipt_row {
    uint32_t number;
    int64_t utc;
    int32_t card;
    int32_t tip;
} receipt_row;

static bool put_receipt(bkcase_target *target, const receipt_row *row) {
    sales_receipt_t made;
    memset(&made, 0, sizeof made);
    made.receipt = row->number;
    made.night = eutime_night(row->utc, CLUB_UTC_OFFSET_S);
    made.complete_utc = row->utc;
    made.card_cents = row->card;
    made.tip_cents = row->tip;
    made.reg = SALES_REG_BAR;
    made.status = SALES_STATUS_COMPLETE;
    made.kind = SALES_KIND_SALE;
    bkcase_target_group(target);
    return bkcase_target_put(target, SALES_RECEIPT_SET, &made, sizeof made);
}

static bool marks(bkcase_target *target, int64_t utc) {
    cardpay_taken_up_to_t viva = {utc};
    sales_taken_up_to_t till = {utc};
    bkcase_target_group(target);
    if (!bkcase_target_put(target, CARDPAY_TAKEN_UP_TO, &viva, sizeof viva)) {
        return false;
    }
    bkcase_target_group(target);
    return bkcase_target_put(target, SALES_TAKEN_UP_TO, &till, sizeof till);
}

static bool week_nights(bkcase_target *target) {
    bool done = sale(target, 1, bkcase_local("2026-11-25", 23, 0), 800);
    done = done && put_receipt(target, &(receipt_row){1, bkcase_local("2026-11-25", 23, 1), 800, 0});
    done = done && sale(target, 2, bkcase_local("2026-11-26", 23, 0), 1000);
    done = done && put_receipt(target, &(receipt_row){2, bkcase_local("2026-11-26", 23, 2), 1200, 0});
    done = done && sale(target, 3, bkcase_local("2026-11-28", 23, 0), 3000);
    done = done && sale(target, 4, bkcase_local("2026-11-29", 1, 0), 2000);
    return done && put_receipt(target, &(receipt_row){3, bkcase_local("2026-11-28", 23, 1), 4500, 500});
}

static bool odd_sunday(bkcase_target *target) {
    cardpay_sale_t tipped = sale_of(31, bkcase_local("2026-11-29", 21, 0), 2200);
    cardpay_sale_t other = sale_of(32, bkcase_local("2026-11-29", 21, 5), 900);
    cardpay_sale_t refunded = sale_of(33, bkcase_local("2026-11-29", 21, 10), 500);
    tipped.tip_cents = 200;
    other.flags = 0;
    refunded.status = CARDPAY_STATUS_REFUNDED;
    return put_sale(target, &tipped) && put_sale(target, &other) && put_sale(target, &refunded) &&
           put_receipt(target, &(receipt_row){40, bkcase_local("2026-11-29", 22, 0), 700, 0});
}

static bool paired_night(bkcase_target *target) {
    int64_t first = bkcase_local("2026-11-21", 22, 0);
    for (uint32_t position = 0; position < PAIRED; position++) {
        int64_t utc = first + (int64_t)position * PAIR_STEP_S;
        bool odd = position == PAIRED - 1u;
        int32_t cents = odd ? ODD_CENTS : PLAIN_CENTS;
        bool done = put_receipt(target, &(receipt_row){100u + position, utc, cents, position < TIPPED ? 100 : 0});
        if (!done || !sale(target, 500u + position, utc + (odd ? ODD_GAP_S : PAIR_GAP_S), cents)) {
            return false;
        }
    }
    return sale(target, 900, bkcase_local("2026-11-22", 1, 12), 1500);
}

static bool long_nights(bkcase_target *target) {
    int64_t long_start = bkcase_local("2026-11-14", 13, 0);
    int64_t fit_start = bkcase_local("2026-11-12", 13, 0);
    for (uint32_t position = 0; position < LONG_SALES; position++) {
        if (!sale(target, 2000u + position, long_start + (int64_t)position * MINUTE_S, 101 + (int32_t)position)) {
            return false;
        }
    }
    for (uint32_t position = 0; position < FIT_SALES; position++) {
        if (!sale(target, 4000u + position, fit_start + (int64_t)position * MINUTE_S, 101 + (int32_t)position)) {
            return false;
        }
    }
    for (uint32_t position = 0; position < FIT_RECEIPTS; position++) {
        if (!put_receipt(target, &(receipt_row){5000u + position, fit_start + (int64_t)position * MINUTE_S, 50000 + (int32_t)position, 0})) {
            return false;
        }
    }
    return true;
}

bool bkcase_facts_card(bkcase_target *target) {
    int64_t evening = bkcase_local("2026-11-29", 18, 0);
    bool done = week_nights(target) && marks(target, evening) && odd_sunday(target);
    done = done && sale(target, 61, bkcase_local("2026-07-10", 21, 30), 1000);
    done = done && sale(target, 62, bkcase_local("2026-01-10", 21, 30), 1000);
    return done && paired_night(target) && long_nights(target);
}

bool bkcase_facts_bare(bkcase_target *target) {
    return put_receipt(target, &(receipt_row){1, bkcase_local("2026-11-29", 22, 0), 700, 0});
}
