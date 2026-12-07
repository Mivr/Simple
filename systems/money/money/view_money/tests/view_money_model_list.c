#include <string.h>

#include "systems/money/money/view_money/tests/view_money_model.h"

typedef struct totals {
    int64_t bar;
    int64_t door;
    int64_t other_register;
    int64_t cash;
    int64_t card;
    int64_t other_payment;
    int64_t tips;
    uint64_t receipts;
    uint64_t voided;
    int64_t forecast_expected;
    int64_t forecast_income;
    int64_t forecast_ahead;
    uint32_t listed;
    uint32_t forecast_nights;
    uint32_t ahead_nights;
    uint32_t not_final;
    uint32_t receipt_nights;
    uint32_t imported_nights;
} totals;

static void add_night(totals *sum, const vm_night *view) {
    const money_sales_shared_night *record = view->record;
    sum->listed++;
    if (record != NULL) {
        sum->bar = vm_add(sum->bar, record->bar_cents);
        sum->door = vm_add(sum->door, record->door_cents);
        sum->other_register = vm_add(sum->other_register, record->other_reg_cents);
        sum->cash = vm_add(sum->cash, record->cash_cents);
        sum->card = vm_add(sum->card, record->card_cents);
        sum->other_payment = vm_add(sum->other_payment, record->other_pay_cents);
        sum->tips = vm_add(sum->tips, record->tip_cents);
        sum->receipts += record->receipts;
        sum->voided += record->voided;
        if (record->source == MONEY_SOURCE_TOTALS) sum->imported_nights++;
        if (record->source == MONEY_SOURCE_RECEIPTS) sum->receipt_nights++;
    }
    if (view->forecast != NULL && !view->started) {
        sum->forecast_ahead = vm_add(sum->forecast_ahead, view->forecast->expected_cents);
        sum->ahead_nights++;
    } else if (view->forecast != NULL) {
        sum->forecast_expected = vm_add(sum->forecast_expected, view->forecast->expected_cents);
        sum->forecast_income = vm_add(sum->forecast_income, vm_income(record));
        sum->forecast_nights++;
    }
    if (view->state == VM_RUNNING || view->state == VM_NOTHING_TAKEN) sum->not_final++;
}

static void put_sum(vm_result *result, int64_t bar, int64_t door, const int64_t *other) {
    view_money_vm_put(result, "income ");
    vm_put_cents(result, vm_add(vm_add(bar, door), other == NULL ? 0 : *other));
    view_money_vm_put(result, " = bar ");
    vm_put_cents(result, bar);
    view_money_vm_put(result, " + door ");
    vm_put_cents(result, door);
    if (other == NULL) return;
    view_money_vm_put(result, " + other ");
    vm_put_cents(result, *other);
}

typedef struct payments {
    int64_t cash;
    int64_t card;
    int64_t other;
    int64_t tips;
} payments;

static void put_payments(vm_result *result, const payments *paid) {
    view_money_vm_put(result, "cash ");
    vm_put_cents(result, paid->cash);
    view_money_vm_put(result, ", card ");
    vm_put_cents(result, paid->card);
    view_money_vm_put(result, ", other ");
    vm_put_cents(result, paid->other);
    view_money_vm_put(result, " | tips ");
    vm_put_cents(result, paid->tips);
    view_money_vm_put(result, " | ");
}

static void put_number(vm_result *result, const char *label, uint64_t value) {
    view_money_vm_put(result, label);
    vm_put_u64(result, value);
}

static void put_income(vm_result *result, const money_sales_shared_night *record) {
    if (record == NULL) {
        view_money_vm_put(result, "no income");
        return;
    }
    if (record->source == MONEY_SOURCE_TOTALS) {
        put_sum(result, record->bar_cents, record->door_cents, NULL);
        return;
    }
    put_sum(result, record->bar_cents, record->door_cents, &record->other_reg_cents);
    view_money_vm_put(result, " | ");
    put_payments(result, &(payments){record->cash_cents, record->card_cents, record->other_pay_cents, record->tip_cents});
    put_number(result, "receipts ", record->receipts);
    put_number(result, ", voided ", record->voided);
    if (record->open > 0) put_number(result, ", open ", record->open);
    if (record->refused > 0) put_number(result, ", refused ", record->refused);
}

static void put_events(vm_result *result, const vm_night *view) {
    if (view->event_count == 0) {
        view_money_vm_put(result, "no events");
        return;
    }
    view_money_vm_put(result, "events: ");
    for (size_t index = 0; index < view->event_count && index < 4; index++) {
        if (index > 0) view_money_vm_put(result, "; ");
        vm_put_event_name(result, view->events[index]);
        if (view->events[index]->core.status == 3) view_money_vm_put(result, ", cancelled");
    }
    if (view->event_count > 4) {
        put_number(result, "; and ", view->event_count - 4);
        view_money_vm_put(result, " more");
    }
}

static void put_line(vm_result *result, const vm_night *view) {
    vm_put_date(result, view->night);
    view_money_vm_put(result, " ");
    vm_put_weekday(result, view->night, false);
    view_money_vm_put(result, " | ");
    if (view->state == VM_IMPORTED) view_money_vm_put(result, "imported");
    if (view->state == VM_FINAL || view->state == VM_FINAL_EMPTY) view_money_vm_put(result, "final");
    if (view->state == VM_NOT_STARTED) view_money_vm_put(result, "not started");
    if (view->state == VM_NOTHING_TAKEN || view->state == VM_RUNNING) view_money_vm_put(result, "not final");
    view_money_vm_put(result, " | ");
    put_income(result, view->record);
    view_money_vm_put(result, " | ");
    if (view->forecast == NULL) {
        view_money_vm_put(result, "forecast none");
    } else {
        view_money_vm_put(result, "forecast ");
        vm_put_cents(result, view->forecast->expected_cents);
        if (view->started) view_money_vm_put(result, ", diff ");
        if (view->started) vm_put_versus(result, vm_income(view->record), view->forecast->expected_cents);
    }
    view_money_vm_put(result, " | ");
    put_events(result, view);
    view_money_vm_put(result, "\n");
}

static void put_forecast_total(vm_result *result, const totals *sum) {
    if (sum->forecast_nights == 0) {
        if (sum->ahead_nights > 0) {
            view_money_vm_put(result, "forecast ");
            vm_put_cents(result, sum->forecast_ahead);
            view_money_vm_put(result, " over ");
            vm_put_count(result, sum->ahead_nights, "night", "nights");
            view_money_vm_put(result, " not started yet");
        }
        view_money_vm_put(result, sum->ahead_nights > 0 ? "; nothing to compare yet.\n" : "no forecast to compare.\n");
        return;
    }
    view_money_vm_put(result, "forecast ");
    vm_put_cents(result, sum->forecast_expected);
    view_money_vm_put(result, " vs income ");
    vm_put_cents(result, sum->forecast_income);
    view_money_vm_put(result, ", diff ");
    vm_put_versus(result, sum->forecast_income, sum->forecast_expected);
    view_money_vm_put(result, " over ");
    vm_put_count(result, sum->forecast_nights, "night", "nights");
    view_money_vm_put(result, " with a forecast.\n");
}

static void put_money_totals(vm_result *result, const totals *sum) {
    bool imported_only = sum->imported_nights > 0 && sum->receipt_nights == 0;
    put_sum(result, sum->bar, sum->door, imported_only ? NULL : &sum->other_register);
    view_money_vm_put(result, " | ");
    if (imported_only) {
        view_money_vm_put(result, "cash, card and tips not known: imported night totals have bar and door only");
    } else {
        put_payments(result, &(payments){sum->cash, sum->card, sum->other_payment, sum->tips});
        put_number(result, "receipts ", sum->receipts);
        put_number(result, ", voided ", sum->voided);
        if (sum->imported_nights > 0) {
            view_money_vm_put(result, " on the ");
            vm_put_count(result, sum->receipt_nights, "night", "nights");
            view_money_vm_put(result, " with POS receipts; cash, card and tips not known for the ");
            vm_put_count(result, sum->imported_nights, "imported night", "imported nights");
        }
    }
    view_money_vm_put(result, " | ");
}

static void put_trailer(vm_result *result, const vm_input *input, const totals *sum) {
    view_money_vm_put(result, "Totals over ");
    vm_put_count(result, sum->listed, "night", "nights");
    view_money_vm_put(result, ": ");
    put_money_totals(result, sum);
    put_forecast_total(result, sum);
    if (sum->not_final > 0) {
        vm_put_u64(result, sum->not_final);
        view_money_vm_put(result, sum->not_final == 1u ? " of these nights is not final.\n" : " of these nights are not final.\n");
    }
    if (input->sales->n_nights >= MONEY_SALES_SHARED_NIGHTS_CAP) {
        view_money_vm_put(result, "Warning: the income table is full (1024 nights); receipts for new nights are refused.\n");
    }
    view_money_vm_put(result, "Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.\n");
}

static void put_lines(vm_result *result, const vm_input *input, size_t limit, uint32_t *shown) {
    const money_answered_money *answered = input->answered;
    uint32_t index = 0;
    vm_night view;
    *shown = 0;
    for (int32_t night = answered->first_night; night <= answered->last_night; night++) {
        size_t mark = result->used;
        vm_night_of(input, night, &view);
        if (!vm_listed(&view)) continue;
        if (index++ < answered->offset) continue;
        put_line(result, &view);
        if (result->used > limit) {
            result->used = mark;
            return;
        }
        (*shown)++;
    }
}

static void sum_nights(const vm_input *input, totals *sum) {
    const money_answered_money *answered = input->answered;
    vm_night view;
    memset(sum, 0, sizeof *sum);
    for (int32_t night = answered->first_night; night <= answered->last_night; night++) {
        vm_night_of(input, night, &view);
        if (vm_listed(&view)) add_night(sum, &view);
    }
}

static void put_heading(vm_result *result, const money_answered_money *answered, const totals *sum) {
    vm_put_count(result, sum->listed, "night", "nights");
    view_money_vm_put(result, " from ");
    vm_put_date(result, answered->first_night);
    view_money_vm_put(result, " to ");
    vm_put_date(result, answered->last_night);
    view_money_vm_put(result, " with income, a forecast or an event. Amounts in EUR, gross (VAT included); income does not include tips.\n");
}

void view_money_vm_list(vm_result *result, const vm_input *input) {
    const money_answered_money *answered = input->answered;
    totals sum;
    static vm_result probe;
    uint32_t shown;
    sum_nights(input, &sum);
    put_heading(result, answered, &sum);
    if (sum.listed == 0) return;
    probe.used = 0;
    put_trailer(&probe, input, &sum);
    put_lines(result, input, 24000u - 128u - probe.used, &shown);
    put_trailer(result, input, &sum);
    if (answered->offset + shown < sum.listed) {
        vm_put_count(result, sum.listed - answered->offset - shown, "more night", "more nights");
        view_money_vm_put(result, " not shown; call again with offset ");
        vm_put_u64(result, answered->offset + shown);
        view_money_vm_put(result, " to see them.\n");
    }
}
