#include "systems/money/money/sales/tests/sales_fuzz_model.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { OFFSET_S = 7200, NIGHTS = 1024, RING = 4096, STEP_S = 600, MOST = 64 };

static sales_figures figures_before;
static sales_figures figures_after;
static int32_t turned[NIGHTS];

static uint32_t used_nights(const money_sales_shared_sales *part) {
    return part->n_nights < NIGHTS ? part->n_nights : NIGHTS;
}

static const money_sales_shared_night *find_night(const money_sales_shared_sales *part, int32_t night) {
    for (uint32_t index = 0; index < used_nights(part); index++) {
        if (part->nights[index].night == night) return &part->nights[index];
    }
    return NULL;
}

static const money_sales_shared_kept *find_kept(const money_sales_shared_sales *part, uint32_t receipt) {
    if (receipt == 0) return NULL;
    for (uint32_t slot = 0; slot < RING; slot++) {
        if (part->kept[slot].receipt == receipt) return &part->kept[slot];
    }
    return NULL;
}

static void push(direct_sink *sink, uint16_t kind, const void *bytes, uint32_t length) {
    uint32_t index = sink->commits;
    if (index >= DIRECT_RECORDS || length > DIRECT_RECORD_BYTES) return;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    memcpy(sink->bytes[index], bytes, length);
    sink->commits++;
    sink->reserves++;
}

typedef struct prediction {
    direct_sink *sink;
    money_sales_shared_sales *after;
} prediction;

static void push_and_fold(const prediction *made, uint16_t kind, const void *bytes, uint32_t length) {
    push(made->sink, kind, bytes, length);
    direct_fold(made->after, kind, bytes, length);
}

static void figures_of_record(const money_sales_shared_sales *part, const money_sales_shared_night *record, int32_t night,
                              sales_figures *out) {
    memset(out, 0, sizeof *out);
    out->fixed.night = night;
    out->fixed.hours = MONEY_FIGURE_HOURS;
    if (record != NULL && record->source <= 2) out->fixed.source = record->source;
    out->fixed.final = out->fixed.source == 2 || part->taken_up_to_utc >= eutime_night_start_utc(night + 1, OFFSET_S);
    for (uint32_t index = 0; record != NULL && index < MONEY_FIGURE_HOURS; index++) {
        out->hours[index] = record->hours[index / 24u][index % 24u];
        out->hours[index].reserved = 0;
    }
}

static void figures_from_scratch(const money_sales_shared_sales *part, int32_t night, sales_figures *out) {
    figures_of_record(part, find_night(part, night), night, out);
}

static bool figures_change(const money_sales_shared_sales *part, const money_sales_shared_sales *after, int32_t night) {
    if (night < MONEY_NIGHT_MIN || night > MONEY_NIGHT_MAX) return false;
    figures_from_scratch(part, night, &figures_before);
    figures_from_scratch(after, night, &figures_after);
    return memcmp(&figures_before, &figures_after, sizeof figures_after) != 0;
}

static bool turned_final(const money_sales_shared_sales *part, const money_sales_shared_sales *after, uint32_t index) {
    int32_t night = part->nights[index].night;
    if (night < MONEY_NIGHT_MIN || night > MONEY_NIGHT_MAX) return false;
    figures_of_record(part, &part->nights[index], night, &figures_before);
    figures_of_record(after, &after->nights[index], night, &figures_after);
    return memcmp(&figures_before, &figures_after, sizeof figures_after) != 0;
}

static void publish(const money_sales_shared_sales *part, const money_sales_shared_sales *after, int32_t night,
                    direct_sink *sink) {
    if (figures_change(part, after, night)) push(sink, MONEY_SALES_NIGHT_FIGURES, &figures_after, sizeof figures_after);
}

static bool fields_bad(const money_sales_receipt *receipt) {
    bool zero = true;
    for (uint32_t index = 0; index < 5; index++) zero = zero && receipt->reserved[index] == 0;
    if (!zero || receipt->receipt == 0 || receipt->reg < 1 || receipt->reg > 3) return true;
    return receipt->status < 1 || receipt->status > 3 || receipt->kind < 1 || receipt->kind > 2;
}

static bool night_bad(const money_sales_receipt *receipt) {
    if (receipt->night < MONEY_NIGHT_MIN || receipt->night > MONEY_NIGHT_MAX || receipt->complete_utc < 0) return true;
    if (receipt->status != 2) return false;
    return receipt->complete_utc == 0 || eutime_night(receipt->complete_utc, OFFSET_S) != receipt->night;
}

static bool amounts_bad(const money_sales_receipt *receipt) {
    int64_t paid = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    int32_t amounts[4] = {receipt->cash_cents, receipt->card_cents, receipt->other_cents, receipt->tip_cents};
    for (uint32_t index = 0; index < 4; index++) {
        if (amounts[index] < 0 || amounts[index] > MONEY_RECEIPT_MAX_CENTS) return true;
    }
    return receipt->tip_cents > paid;
}

static uint8_t problem_of(const money_sales_receipt *receipt) {
    if (fields_bad(receipt)) return 1;
    if (night_bad(receipt)) return 2;
    return amounts_bad(receipt) ? 3 : 0;
}

static uint8_t refusal_of(const money_sales_shared_sales *part, const money_sales_receipt *receipt) {
    uint8_t problem = problem_of(receipt);
    if (problem != 0) return problem;
    if (find_kept(part, receipt->receipt) == NULL && receipt->night <= part->frozen_up_to_night) return 5;
    if (find_night(part, receipt->night) == NULL && part->n_nights >= NIGHTS) return 7;
    return 0;
}

static bool same_as_kept(const money_sales_shared_kept *kept, const money_sales_receipt *receipt) {
    money_sales_receipt stored;
    memcpy(&stored, kept, sizeof stored);
    stored.complete_utc = receipt->complete_utc;
    return memcmp(&stored, receipt, sizeof stored) == 0;
}

static int64_t within_totals(int64_t cents) {
    return cents < 0 ? 0 : (cents > MONEY_NIGHT_MAX_CENTS ? MONEY_NIGHT_MAX_CENTS : cents);
}

static void drop_totals(const money_sales_shared_sales *part, int32_t night, const prediction *made) {
    const money_sales_shared_night *record = find_night(part, night);
    money_sales_night_totals dropped;
    if (record == NULL || record->source != 2) return;
    memset(&dropped, 0, sizeof dropped);
    dropped.night = night;
    dropped.bar_cents = within_totals(record->bar_cents);
    dropped.door_cents = within_totals(record->door_cents);
    push_and_fold(made, MONEY_SALES_NIGHT_TOTALS_DROPPED, &dropped, sizeof dropped);
}

static void refuse(const prediction *made, const money_sales_rejected *rejected) {
    push_and_fold(made, MONEY_SALES_REJECTED, rejected, sizeof *rejected);
}

void sales_fmodel_put(const money_sales_shared_sales *part, const money_sales_receipt *receipt, direct_sink *predicted,
                money_sales_shared_sales *after) {
    money_sales_receipt fact = *receipt;
    const money_sales_shared_kept *kept = find_kept(part, receipt->receipt);
    money_sales_rejected rejected = {.receipt = receipt->receipt, .night = receipt->night, .command = 1};
    prediction made = {.sink = predicted, .after = after};
    memset(predicted, 0, sizeof *predicted);
    memcpy(after, part, sizeof *after);
    if (fact.status == 3) fact.cash_cents = fact.card_cents = fact.other_cents = fact.tip_cents = 0;
    rejected.reason = refusal_of(part, &fact);
    if (rejected.reason != 0) {
        refuse(&made, &rejected);
        return;
    }
    if (kept != NULL && same_as_kept(kept, &fact)) return;
    drop_totals(part, fact.night, &made);
    push_and_fold(&made, MONEY_SALES_RECEIPT_SET, &fact, sizeof fact);
    if (kept != NULL && kept->night != fact.night) publish(part, after, kept->night, predicted);
    publish(part, after, fact.night, predicted);
}

static bool mark_is_nothing(int64_t stored, int64_t up_to_utc) {
    if (up_to_utc <= stored) return true;
    if (stored <= up_to_utc - STEP_S) return false;
    return eutime_night(up_to_utc, OFFSET_S) == eutime_night(stored, OFFSET_S);
}

static uint32_t collect_turned(const money_sales_shared_sales *part, const money_sales_shared_sales *after) {
    uint32_t count = 0;
    int32_t last = INT32_MIN;
    for (uint32_t index = 0; index < used_nights(part); index++) {
        int32_t night = part->nights[index].night;
        if (index > 0 && night <= last) continue;
        last = night;
        if (turned_final(part, after, index)) turned[count++] = night;
    }
    return count;
}

void fmodel_mark(const money_sales_shared_sales *part, int64_t up_to_utc, direct_sink *predicted,
                 money_sales_shared_sales *after) {
    money_sales_mark mark = {.up_to_utc = up_to_utc};
    money_sales_rejected rejected = {.command = 3, .reason = 4};
    prediction made = {.sink = predicted, .after = after};
    uint32_t count;
    memset(predicted, 0, sizeof *predicted);
    memcpy(after, part, sizeof *after);
    if (up_to_utc <= 0 || up_to_utc >= eutime_night_start_utc(MONEY_NIGHT_MAX + 1, OFFSET_S)) {
        refuse(&made, &rejected);
        return;
    }
    if (mark_is_nothing(part->taken_up_to_utc, up_to_utc)) return;
    push_and_fold(&made, MONEY_SALES_TAKEN_UP_TO, &mark, sizeof mark);
    count = collect_turned(part, after);
    for (uint32_t index = count > MOST ? count - MOST : 0; index < count; index++) {
        figures_from_scratch(after, turned[index], &figures_after);
        push(predicted, MONEY_SALES_NIGHT_FIGURES, &figures_after, sizeof figures_after);
    }
}

bool fmodel_same_outputs(const direct_sink *predicted, const direct_sink *actual) {
    if (predicted->commits != actual->commits || actual->reserves != actual->commits) return false;
    for (uint32_t index = 0; index < actual->commits && index < DIRECT_RECORDS; index++) {
        if (predicted->kinds[index] != actual->kinds[index] || predicted->lengths[index] != actual->lengths[index]) return false;
        if (memcmp(predicted->bytes[index], actual->bytes[index], actual->lengths[index]) != 0) return false;
    }
    return true;
}
