#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/tests/payreq_model.h"

enum { LOOKBACK = 14, GAP_MIN = 100, WORD = 64, NO_POSITION = INT32_MAX };

static bool pair_valid(uint16_t kind, uint32_t subject) {
    if (kind == BANK_NOTIFY_PAYMENT_OVERDUE) return subject >= 1u && subject <= BANK_REQUESTS_MAX;
    return kind == BANK_NOTIFY_CARD_GAP && subject >= BANK_DAY_MIN && subject <= BANK_DAY_MAX;
}

static bool bit_set(const payreq_raises *raises, uint16_t kind, uint32_t subject) {
    const uint64_t *words = kind == BANK_NOTIFY_PAYMENT_OVERDUE ? raises->requests : raises->nights;
    uint32_t bit = kind == BANK_NOTIFY_PAYMENT_OVERDUE ? subject - 1u : subject - BANK_DAY_MIN;
    return ((words[bit / WORD] >> (bit % WORD)) & 1u) != 0u;
}

static bool pending_on(const payreq_raises *raises, uint16_t kind, uint32_t subject) {
    for (uint32_t slot = 0; slot < PAYREQ_PENDING_CAP; slot++) {
        const payreq_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->kind == kind && pending->subject == subject) return true;
    }
    return false;
}

static bool pair_free(const payreq_raises *raises, uint16_t kind, uint32_t subject) {
    return pair_valid(kind, subject) && !bit_set(raises, kind, subject) && !pending_on(raises, kind, subject);
}

static bool table_room(const payreq_raises *raises) {
    for (uint32_t slot = 0; slot < PAYREQ_PENDING_CAP; slot++) {
        if (raises->pending[slot].used == 0) return true;
    }
    return false;
}

static model_raise overdue(const model_world *world, int64_t now_s) {
    model_raise raise;
    int32_t today = eutime_local_day(now_s, PAYREQ_UTC_OFFSET_S);
    uint32_t used = world->bank->n_requests < BANK_REQUESTS_MAX ? world->bank->n_requests : BANK_REQUESTS_MAX;
    memset(&raise, 0, sizeof raise);
    for (uint32_t request = 1; request <= used; request++) {
        const money_bank_request *record = &world->bank->request[request - 1u];
        if (record->status != MONEY_BANK_REQUESTED || record->due_day >= today) continue;
        if (!pair_free(world->raises, BANK_NOTIFY_PAYMENT_OVERDUE, request)) continue;
        raise = (model_raise){.raised = true, .kind = BANK_NOTIFY_PAYMENT_OVERDUE, .subject = request,
                              .amount_cents = record->amount_cents};
        raise.title_bytes = (uint32_t)snprintf(raise.title, sizeof raise.title, "Payment %u overdue", request);
        return raise;
    }
    return raise;
}

static uint32_t bank_position(const money_bank_bank *bank, int32_t night) {
    uint32_t low = 0;
    uint32_t high = bank->n_nights < MONEY_BANK_NIGHTS_CAP ? bank->n_nights : MONEY_BANK_NIGHTS_CAP;
    uint32_t used = high;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (bank->night[middle].night < night) low = middle + 1u;
        if (bank->night[middle].night >= night) high = middle;
    }
    return low < used && bank->night[low].night == night ? low : NO_POSITION;
}

static uint32_t sales_position(const money_sales_shared_sales *sales, int32_t night) {
    uint32_t low = 0;
    uint32_t high = sales->n_nights < MONEY_SALES_SHARED_NIGHTS_CAP ? sales->n_nights : MONEY_SALES_SHARED_NIGHTS_CAP;
    uint32_t used = high;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (sales->nights[middle].night < night) low = middle + 1u;
        if (sales->nights[middle].night >= night) high = middle;
    }
    return low < used && sales->nights[low].night == night ? low : NO_POSITION;
}

static bool finals(const model_world *world, int32_t night, uint32_t fiscal) {
    bool totals = fiscal != NO_POSITION && world->sales->nights[fiscal].source == MONEY_SOURCE_TOTALS;
    if (night < BANK_DAY_MIN || night > BANK_DAY_MAX) return false;
    if (world->bank->taken_up_to_utc < eutime_night_start_utc(night + 1, MONEY_BANK_UTC_OFFSET_S)) return false;
    if (totals) return true;
    return world->sales->taken_up_to_utc >= eutime_night_start_utc(night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

static bool gap_of(const model_world *world, int32_t night, int64_t *gap) {
    uint32_t viva = bank_position(world->bank, night);
    uint32_t fiscal = sales_position(world->sales, night);
    int64_t left = viva == NO_POSITION ? 0 : world->bank->night[viva].amount_cents;
    int64_t right = fiscal == NO_POSITION ? 0 : world->sales->nights[fiscal].card_cents;
    if (!finals(world, night, fiscal) || (viva == NO_POSITION && fiscal == NO_POSITION)) return false;
    if (right < 0 && left > INT64_MAX + right) *gap = INT64_MAX;
    else if (right > 0 && left < INT64_MIN + right) *gap = INT64_MIN;
    else *gap = left - right;
    return *gap > GAP_MIN;
}

static model_raise card_gap(const model_world *world, int64_t now_s) {
    model_raise raise;
    char day[EUTIME_DAY_TEXT_BYTES + 1];
    int32_t tonight = eutime_night(now_s, PAYREQ_UTC_OFFSET_S);
    memset(&raise, 0, sizeof raise);
    for (int32_t night = tonight - LOOKBACK; night < tonight; night++) {
        int64_t gap = 0;
        size_t day_bytes;
        if (!gap_of(world, night, &gap) || !pair_free(world->raises, BANK_NOTIFY_CARD_GAP, (uint32_t)night)) continue;
        day_bytes = eutime_day_to_text(night, day, sizeof day);
        if (day_bytes == 0) continue;
        raise = (model_raise){.raised = true, .kind = BANK_NOTIFY_CARD_GAP, .subject = (uint32_t)night,
                              .night = night, .amount_cents = gap};
        raise.title_bytes = (uint32_t)snprintf(raise.title, sizeof raise.title, "Card gap %.*s", (int)day_bytes, day);
        return raise;
    }
    return raise;
}

model_raise payreq_model_tick(const model_world *world, int64_t time_us) {
    model_raise none;
    model_raise raise;
    int64_t now_s = 0;
    memset(&none, 0, sizeof none);
    if (!table_room(world->raises) || !model_now_s(time_us, &now_s) || now_s > (int64_t)UINT32_MAX) return none;
    raise = overdue(world, now_s);
    return raise.raised ? raise : card_gap(world, now_s);
}

model_raise payreq_model_refusal(const model_world *world, const ev_step_refused *refusal) {
    model_raise raise;
    memset(&raise, 0, sizeof raise);
    if (refusal->origin_seq == 0 || refusal->origin_system != world->system) return raise;
    for (uint32_t slot = 0; slot < PAYREQ_PENDING_CAP; slot++) {
        const payreq_pending *pending = &world->raises->pending[slot];
        if (pending->used == 0 || pending->seq != refusal->origin_seq) continue;
        if (!pair_valid(pending->kind, pending->subject)) continue;
        raise = (model_raise){.raised = true, .kind = pending->kind, .subject = pending->subject};
        return raise;
    }
    return raise;
}
