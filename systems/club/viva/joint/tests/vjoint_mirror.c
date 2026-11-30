#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/joint/tests/vjoint.h"

enum { IBAN_ROOM = 48 };

typedef struct {
    uint32_t sales;
    uint32_t other_sales;
    uint32_t not_counted;
    int64_t amount_cents;
    int64_t tip_cents;
    int64_t other_cents;
    int64_t commission_cents;
    int64_t not_counted_cents;
} totals_t;

uint8_t vj_status_code(char status) {
    static const char k_codes[] = "FEARXM";
    const char *found = status == '\0' ? NULL : strchr(k_codes, status);
    return found == NULL ? CARDPAY_STATUS_OTHER : (uint8_t)(found - k_codes + 1);
}

static bool till(uint32_t terminal) { return terminal == VJ_TILL || terminal == VJ_TILL_TWO; }

static int32_t night_of(const vj_sale_t *sale) { return eutime_night(sale->ins_utc, CLUB_UTC_OFFSET_S); }

const cardpay_sale_t *vj_mirrored(uint32_t number) {
    uint8_t sale_id[CLUB_ID_BYTES];
    vj_uuid_bytes(number, sale_id);
    return cardpay_sale(vj_cardpay(), sale_id);
}

static uint8_t flags_of(const vj_sale_t *sale) {
    uint8_t flags = till(sale->terminal) ? CARDPAY_FLAG_TILL : 0;
    if (sale->parent != 0) flags |= CARDPAY_FLAG_HAS_PARENT;
    return flags;
}

static bool visible(const vj_sale_t *sale) {
    return sale->currency == VIVA_CURRENCY_EUR && sale->ins_utc <= vj_last_tick();
}

static bool sale_matches(const vj_sale_t *sale, const cardpay_sale_t *mirrored) {
    if (!visible(sale)) return mirrored == NULL;
    return mirrored != NULL && mirrored->ins_utc == sale->ins_utc && mirrored->night == night_of(sale) &&
           mirrored->amount_cents == sale->amount_cents && mirrored->tip_cents == sale->tip_cents &&
           mirrored->commission_cents == sale->commission_cents && mirrored->terminal == sale->terminal &&
           mirrored->status == vj_status_code(sale->status) && mirrored->type == sale->type &&
           mirrored->flags == flags_of(sale);
}

size_t vj_sale_mismatches(int32_t first_night, int32_t last_night) {
    size_t mismatches = 0;
    for (size_t index = 0; index < vj_viva.n_sales; index++) {
        const vj_sale_t *sale = &vj_viva.sales[index];
        int32_t night = night_of(sale);
        if (night < first_night || night > last_night) continue;
        if (!sale_matches(sale, vj_mirrored(sale->number))) mismatches++;
    }
    return mismatches;
}

static void add_sale(totals_t *totals, const vj_sale_t *sale) {
    bool counted = vj_status_code(sale->status) == CARDPAY_STATUS_FINISHED && sale->type == CARDPAY_TYPE_CHARGE;
    if (!counted) {
        totals->not_counted++;
        totals->not_counted_cents += sale->amount_cents;
        return;
    }
    totals->commission_cents += sale->commission_cents;
    if (!till(sale->terminal)) {
        totals->other_sales++;
        totals->other_cents += sale->amount_cents;
        return;
    }
    totals->sales++;
    totals->amount_cents += sale->amount_cents;
    totals->tip_cents += sale->tip_cents;
}

static totals_t expected_night(int32_t night) {
    totals_t totals;
    memset(&totals, 0, sizeof totals);
    for (size_t index = 0; index < vj_viva.n_sales; index++) {
        const vj_sale_t *sale = &vj_viva.sales[index];
        if (visible(sale) && night_of(sale) == night) add_sale(&totals, sale);
    }
    return totals;
}

static bool night_matches(const totals_t *totals, const cardpay_night_t *record) {
    if (record == NULL) return totals->sales + totals->other_sales + totals->not_counted == 0;
    return record->sales == totals->sales && record->other_sales == totals->other_sales &&
           record->not_counted == totals->not_counted && record->amount_cents == totals->amount_cents &&
           record->tip_cents == totals->tip_cents && record->other_cents == totals->other_cents &&
           record->commission_cents == totals->commission_cents &&
           record->not_counted_cents == totals->not_counted_cents && record->refused == 0;
}

size_t vj_night_mismatches(int32_t first_night, int32_t last_night) {
    size_t mismatches = 0;
    for (int32_t night = first_night; night <= last_night; night++) {
        totals_t totals = expected_night(night);
        if (!night_matches(&totals, cardpay_night(vj_cardpay(), night))) mismatches++;
    }
    return mismatches;
}

const wallet_payee_t *vj_mirrored_payee(uint32_t number) {
    char text[VJ_UUID_TEXT + 1];
    uint8_t account[CLUB_ID_BYTES];
    size_t len = vj_uuid_text(number, text);
    if (len == 0 || !wallet_id_from_text((core_str_t){text, len}, account)) return NULL;
    return wallet_payee(vj_wallet(), account);
}

static core_str_t plain_iban(const char *iban, char *out) {
    size_t len = 0;
    for (const char *symbol = iban; *symbol != '\0' && len < IBAN_ROOM; symbol++) {
        if (*symbol == ' ') continue;
        out[len++] = (*symbol >= 'a' && *symbol <= 'z') ? (char)(*symbol - 'a' + 'A') : *symbol;
    }
    return (core_str_t){out, len};
}

static bool text_matches(const char *expected, core_str_t mirrored, bool cut) {
    size_t len = strlen(expected);
    if (len <= WALLET_NAME_MAX) return !cut && core_str_eq(mirrored, (core_str_t){expected, len});
    return cut && mirrored.len <= WALLET_NAME_MAX && mirrored.len + 4u > WALLET_NAME_MAX &&
           memcmp(mirrored.ptr, expected, mirrored.len) == 0;
}

static bool payee_matches(const vj_payee_t *payee, const wallet_payee_t *mirrored) {
    char iban[IBAN_ROOM];
    uint8_t archived = payee->archived ? WALLET_BENEFICIARY_ARCHIVED : 0;
    return mirrored != NULL && (mirrored->flags & WALLET_BENEFICIARY_GONE) == 0 &&
           (mirrored->flags & WALLET_BENEFICIARY_ARCHIVED) == archived && mirrored->currency == payee->currency &&
           core_str_eq(wallet_payee_iban(mirrored), plain_iban(payee->iban, iban)) &&
           text_matches(payee->name, wallet_payee_name(mirrored),
                        (mirrored->flags & WALLET_BENEFICIARY_NAME_CUT) != 0) &&
           text_matches(payee->friendly, wallet_payee_friendly(mirrored),
                        (mirrored->flags & WALLET_BENEFICIARY_FRIENDLY_CUT) != 0);
}

size_t vj_payee_mismatches(bool removed_known_gone) {
    size_t mismatches = 0;
    for (size_t index = 0; index < vj_viva.n_payees; index++) {
        const vj_payee_t *payee = &vj_viva.payees[index];
        const wallet_payee_t *mirrored = vj_mirrored_payee(payee->number);
        bool gone = mirrored != NULL && (mirrored->flags & WALLET_BENEFICIARY_GONE) != 0;
        if (payee->broken) {
            if (mirrored != NULL) mismatches++;
            continue;
        }
        if (!payee->removed && !payee_matches(payee, mirrored)) mismatches++;
        if (payee->removed && removed_known_gone && mirrored != NULL && !gone) mismatches++;
        if (payee->removed && !removed_known_gone && (mirrored == NULL || gone)) mismatches++;
    }
    return mismatches;
}
