#include <stdio.h>
#include <string.h>

#include "systems/money/money/view_money/tests/view_money_model.h"

static void put_uuid(vm_result *result, const uint8_t identity[16]) {
    char text[40];
    (void)snprintf(text, sizeof text, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", identity[0],
                   identity[1], identity[2], identity[3], identity[4], identity[5], identity[6], identity[7],
                   identity[8], identity[9], identity[10], identity[11], identity[12], identity[13], identity[14],
                   identity[15]);
    view_money_vm_put(result, text);
}

static void put_state_name(vm_result *result, const vm_input *input, const vm_night *view) {
    if (view->state == VM_IMPORTED) view_money_vm_put(result, "final, from imported night totals (bar and door only, no tips)");
    if (view->state == VM_FINAL) view_money_vm_put(result, "final");
    if (view->state == VM_FINAL_EMPTY) view_money_vm_put(result, "final, no receipts");
    if (view->state == VM_NOTHING_TAKEN) {
        view_money_vm_put(result, view->record != NULL ? "not final, the receipts are still being taken in"
                                            : "not final, no receipts taken in yet");
    }
    if (view->state == VM_RUNNING) {
        view_money_vm_put(result, "not final, receipts taken in up to ");
        vm_put_time(result, input->sales->taken_up_to_utc);
    }
}

static void put_state(vm_result *result, const vm_input *input, const vm_night *view) {
    int64_t now = input->time_us == INT64_MIN ? 0 : input->time_us / 1000000;
    if (view->state == VM_NOT_STARTED) {
        view_money_vm_put(result, "not started; it starts ");
        vm_put_time(result, view->start_utc);
        return;
    }
    put_state_name(result, input, view);
    if (view->final) return;
    view_money_vm_put(result, now >= view->end_utc ? "; the night ended " : "; the night ends ");
    vm_put_time(result, view->end_utc);
}

static void put_events(vm_result *result, const vm_night *view) {
    if (view->event_count == 0) {
        view_money_vm_put(result, "Events: none in the calendar.\n");
        return;
    }
    view_money_vm_put(result, "Events: ");
    for (size_t index = 0; index < view->event_count; index++) {
        const money_venue_event *event = view->events[index];
        if (index > 0) view_money_vm_put(result, ", ");
        vm_put_event_name(result, event);
        view_money_vm_put(result, " (event ");
        put_uuid(result, event->core.event_id);
        if (event->core.status == 3) view_money_vm_put(result, ", cancelled");
        view_money_vm_put(result, ")");
    }
    view_money_vm_put(result, ".\n");
}

static void put_number(vm_result *result, const char *label, uint64_t value) {
    view_money_vm_put(result, label);
    vm_put_u64(result, value);
}

static void put_paid(vm_result *result, const money_sales_shared_night *record) {
    view_money_vm_put(result, ".\nPaid ");
    vm_put_cents(result, vm_add(vm_add(record->cash_cents, record->card_cents), record->other_pay_cents));
    view_money_vm_put(result, " EUR: cash ");
    vm_put_cents(result, record->cash_cents);
    view_money_vm_put(result, ", card ");
    vm_put_cents(result, record->card_cents);
    view_money_vm_put(result, ", other ");
    vm_put_cents(result, record->other_pay_cents);
    view_money_vm_put(result, "; this includes tips ");
    vm_put_cents(result, record->tip_cents);
    view_money_vm_put(result, ".\nTips ");
    vm_put_cents(result, record->tip_cents);
    view_money_vm_put(result, " EUR: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.\n");
    put_number(result, "Receipts ", record->receipts);
    put_number(result, ", refunds ", record->refunds);
    put_number(result, ", voided ", record->voided);
    view_money_vm_put(result, ".\n");
}

static void put_money(vm_result *result, const vm_night *view) {
    const money_sales_shared_night *record = view->record;
    bool imported;
    if (record == NULL) {
        view_money_vm_put(result, "No income recorded.\n");
        return;
    }
    imported = record->source == MONEY_SOURCE_TOTALS;
    view_money_vm_put(result, imported || view->final ? "Income " : "Income so far ");
    vm_put_cents(result, vm_income(record));
    view_money_vm_put(result, imported ? " EUR (gross, VAT included): bar " : " EUR (gross, VAT included; tips not included): bar ");
    vm_put_cents(result, record->bar_cents);
    view_money_vm_put(result, ", door ");
    vm_put_cents(result, record->door_cents);
    if (imported) {
        view_money_vm_put(result, ".\n");
        return;
    }
    view_money_vm_put(result, ", other ");
    vm_put_cents(result, record->other_reg_cents);
    put_paid(result, record);
}

static void put_notes(vm_result *result, const money_sales_shared_night *stored) {
    if (stored == NULL) return;
    if (stored->open > 0) {
        put_number(result, "Open receipts, not counted until completed: ", stored->open);
        view_money_vm_put(result, ", paid ");
        vm_put_cents(result, stored->open_cents);
        view_money_vm_put(result, " EUR.\n");
    }
    if (stored->refused > 0) {
        view_money_vm_put(result, "Refused corrections: ");
        vm_put_u64(result, stored->refused);
        view_money_vm_put(result, " deliveries for receipts older than the kept window; the totals above may be off by them.\n");
    }
    if (stored->totals_dropped != 0) view_money_vm_put(result, "Imported night totals for this night were replaced by POS receipts.\n");
}

static void put_part_versus(vm_result *result, const char *label, int64_t actual, int64_t expected) {
    int64_t difference = vm_sub(actual, expected);
    view_money_vm_put(result, label);
    vm_put_signed(result, difference);
    view_money_vm_put(result, " EUR (");
    vm_put_percent(result, difference, expected);
    view_money_vm_put(result, ")");
}

static void put_forecast(vm_result *result, const vm_night *view) {
    const forecast_record *forecast = view->forecast;
    const money_sales_shared_night *record = view->record;
    if (forecast == NULL) {
        view_money_vm_put(result, "Forecast: none.\n");
        return;
    }
    view_money_vm_put(result, "Forecast ");
    vm_put_forecast(result, forecast);
    view_money_vm_put(result, ".\n");
    if (!view->started) return;
    view_money_vm_put(result, view->final ? "Difference to expected: " : "Difference to expected so far: ");
    put_part_versus(result, "", vm_income(record), forecast->expected_cents);
    if ((forecast->has & 4u) != 0u) put_part_versus(result, "; bar ", record == NULL ? 0 : record->bar_cents, forecast->bar_cents);
    if ((forecast->has & 8u) != 0u) put_part_versus(result, "; door ", record == NULL ? 0 : record->door_cents, forecast->door_cents);
    view_money_vm_put(result, ".\n");
}

void vm_get(vm_result *result, const vm_input *input) {
    vm_night view;
    vm_night_of(input, input->answered->night, &view);
    view_money_vm_put(result, "Night ");
    vm_put_date(result, view.night);
    view_money_vm_put(result, " (");
    vm_put_weekday(result, view.night, true);
    view_money_vm_put(result, "): ");
    put_state(result, input, &view);
    view_money_vm_put(result, ".\n");
    put_events(result, &view);
    put_money(result, &view);
    put_notes(result, view.stored);
    put_forecast(result, &view);
    if (input->sales->n_nights >= MONEY_SALES_SHARED_NIGHTS_CAP) {
        view_money_vm_put(result, "Warning: the income table is full (1024 nights); receipts for new nights are refused.\n");
    }
}
