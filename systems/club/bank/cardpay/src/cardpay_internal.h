#ifndef CARDPAY_SRC_INTERNAL_H
#define CARDPAY_SRC_INTERNAL_H

#include "systems/club/bank/cardpay/cardpay.h"

enum {
    CARDPAY_VALID = 0,
    CARDPAY_NIGHT_ABSENT = CARDPAY_NIGHTS_CAP,
    CARDPAY_KEPT_ABSENT = CARDPAY_KEPT_CAP,
    CARDPAY_FLAGS_KNOWN = CARDPAY_FLAG_TILL | CARDPAY_FLAG_HAS_PARENT
};

typedef enum { CARDPAY_LIST_ALL = 0, CARDPAY_LIST_COUNTED_TILL = 1 } cardpay_list_t;

const ev_type_t *cardpay_row(uint16_t type_id);

bool cardpay_night_in_range(int32_t night);
bool cardpay_id_is_zero(const uint8_t sale_id[CLUB_ID_BYTES]);
uint8_t cardpay_sale_problem(const cardpay_sale_t *sale);
uint8_t cardpay_mark_problem(const cardpay_taken_up_to_t *mark);

uint32_t cardpay_nights_used(const cardpay_slice_t *slice);
uint32_t cardpay_night_lower_bound(const cardpay_slice_t *slice, int32_t night);
uint32_t cardpay_night_index(const cardpay_slice_t *slice, int32_t night);
uint32_t cardpay_kept_index(const cardpay_slice_t *slice, const uint8_t sale_id[CLUB_ID_BYTES]);
bool cardpay_night_needs_room(const cardpay_slice_t *slice, int32_t night);

size_t cardpay_collect(const cardpay_slice_t *slice, int32_t night, cardpay_list_t which, const cardpay_sale_t **out,
                       size_t cap, size_t *found);

void cardpay_tally_add(cardpay_night_t *night, const cardpay_sale_t *sale);
void cardpay_tally_remove(cardpay_night_t *night, const cardpay_sale_t *sale);
#endif
