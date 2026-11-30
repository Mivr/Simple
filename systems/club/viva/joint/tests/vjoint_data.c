#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/joint/tests/vjoint.h"

enum {
    FIRST_SALE_AFTER_NOON_S = 10 * VJ_HOUR,
    SALE_GAP_S = 25 * VJ_MINUTE,
    BASE_CENTS = 1200,
    STEP_CENTS = 150,
    NIGHT_CENTS = 37,
    TIP_CENTS = 200,
    REFUND_TYPE = 7,
    REFUND_CENTS = -1500,
    OTHER_CURRENCY = 975,
    NIGHT_SALES_BASE = 4,
    NIGHT_NUMBERS = 100,
    REFUND_NUMBER_AT = 90,
    FOREIGN_NUMBER_AT = 91
};

static const char k_letters[] = "FAERXM";

vj_sale_t *vj_add_sale(uint32_t number, int64_t ins_utc, int32_t amount_cents, uint32_t terminal) {
    vj_sale_t *sale;
    if (vj_viva.n_sales >= VJ_SALES_CAP) return NULL;
    sale = &vj_viva.sales[vj_viva.n_sales++];
    memset(sale, 0, sizeof *sale);
    sale->number = number;
    sale->ins_utc = ins_utc;
    sale->amount_cents = amount_cents;
    sale->commission_cents = amount_cents > 0 ? amount_cents / 100 : 0;
    sale->terminal = terminal;
    sale->currency = VIVA_CURRENCY_EUR;
    sale->type = CARDPAY_TYPE_CHARGE;
    sale->status = 'F';
    return sale;
}

vj_sale_t *vj_sale_of(uint32_t number) {
    for (size_t index = 0; index < vj_viva.n_sales; index++) {
        if (vj_viva.sales[index].number == number) return &vj_viva.sales[index];
    }
    return NULL;
}

static uint32_t terminal_of(size_t position) {
    if (position == 1) return VJ_ONLINE;
    return position % 4 == 3 ? VJ_TILL_TWO : VJ_TILL;
}

void vj_seed_night(int32_t night, uint32_t first_number, size_t count) {
    int64_t first_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + FIRST_SALE_AFTER_NOON_S;
    for (size_t position = 0; position < count; position++) {
        int32_t cents = BASE_CENTS + STEP_CENTS * (int32_t)position + NIGHT_CENTS * (night % NIGHT_NUMBERS);
        vj_sale_t *sale = vj_add_sale(first_number + (uint32_t)position, first_utc + (int64_t)position * SALE_GAP_S,
                                      cents, terminal_of(position));
        if (sale == NULL) return;
        if (position % 3 == 0) sale->tip_cents = TIP_CENTS;
        if (position + 1u == count) sale->status = k_letters[(size_t)night % (sizeof k_letters - 1u)];
    }
}

static void seed_odd_rows(int32_t night, uint32_t first_number) {
    int64_t at_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + FIRST_SALE_AFTER_NOON_S + VJ_HOUR;
    vj_sale_t *refund = vj_add_sale(first_number + REFUND_NUMBER_AT, at_utc, REFUND_CENTS, VJ_TILL);
    vj_sale_t *foreign = vj_add_sale(first_number + FOREIGN_NUMBER_AT, at_utc + VJ_MINUTE, BASE_CENTS, VJ_TILL);
    if (refund != NULL) {
        refund->type = REFUND_TYPE;
        refund->parent = first_number;
    }
    if (foreign != NULL) foreign->currency = OTHER_CURRENCY;
}

void vj_seed_week(void) {
    int32_t first_night = eutime_night(VJ_FIRST_NIGHT_NOON, CLUB_UTC_OFFSET_S);
    for (int32_t offset = 0; offset < VJ_WEEK_NIGHTS; offset++) {
        uint32_t first_number = VJ_FIRST_SALE + (uint32_t)offset * NIGHT_NUMBERS;
        vj_seed_night(first_night + offset, first_number, NIGHT_SALES_BASE + (size_t)offset);
        if (offset == 2) seed_odd_rows(first_night + offset, first_number);
    }
}

void vj_seed_wallets(void) {
    vj_viva.wallets[0] = (vj_wallet_t){VJ_PRIMARY_WALLET, 420000, 415000, true};
    vj_viva.wallets[1] = (vj_wallet_t){VJ_SECOND_WALLET, 1250, 1250, false};
    vj_viva.n_wallets = 2;
}

static void copy_text(char *out, size_t cap, const char *text) {
    size_t len = text == NULL ? 0 : strlen(text);
    if (len >= cap) len = cap - 1u;
    memset(out, 0, cap);
    if (len > 0) memcpy(out, text, len);
}

vj_payee_t *vj_add_payee(uint32_t number, const char *iban, const char *name, const char *friendly) {
    vj_payee_t *payee;
    if (vj_viva.n_payees >= VJ_PAYEES_CAP) return NULL;
    payee = &vj_viva.payees[vj_viva.n_payees++];
    memset(payee, 0, sizeof *payee);
    payee->number = number;
    payee->currency = VIVA_CURRENCY_EUR;
    copy_text(payee->iban, sizeof payee->iban, iban);
    copy_text(payee->name, sizeof payee->name, name);
    copy_text(payee->friendly, sizeof payee->friendly, friendly);
    return payee;
}

vj_payee_t *vj_payee_of(uint32_t number) {
    for (size_t index = 0; index < vj_viva.n_payees; index++) {
        if (vj_viva.payees[index].number == number) return &vj_viva.payees[index];
    }
    return NULL;
}

void vj_seed_payees(void) {
    vj_payee_t *archived;
    vj_payee_t *without_currency;
    (void)vj_add_payee(VJ_FIRST_PAYEE, "BG45 QQQQ 0000 1111 2222 33", "Invented Drinks Supplier", "Drinks");
    without_currency = vj_add_payee(VJ_FIRST_PAYEE + 1u, "BG98QQQQ00004444555566",
                                    "\xD0\x98\xD0\xB7\xD0\xBC\xD0\xB8\xD1\x81\xD0\xBB\xD0\xB5\xD0\xBD "
                                    "\xD0\x94\xD0\xBE\xD1\x81\xD1\x82\xD0\xB0\xD0\xB2\xD1\x87\xD0\xB8\xD0\xBA "
                                    "\xD0\x95\xD0\x9E\xD0\x9E\xD0\x94 \xD0\xA1\xD0\xBE\xD1\x84\xD0\xB8\xD1\x8F",
                                    "");
    archived = vj_add_payee(VJ_FIRST_PAYEE + 2u, "bg54qqqq00007777888899", "Invented Former Landlord", "Rent");
    (void)vj_add_payee(VJ_FIRST_PAYEE + 3u, "BG89QQQQ00001212343456",
                       "Invented Sound And Light Equipment Rental Services Company", "Sound");
    if (without_currency != NULL) without_currency->currency = 0;
    if (archived != NULL) archived->archived = true;
}
