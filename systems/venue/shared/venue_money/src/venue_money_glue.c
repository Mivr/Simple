#include <stddef.h>
#include <string.h>

#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/shared/venue_money/src/venue_money_glue.h"

static void venue_money_money_thunk_night_figures(void *state, const ev_head *head, const unsigned char *payload) {
    money_sales_night_figures event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_money_money_on_night_figures(state, head, &event, tail);
}

static void venue_money_money_thunk_device_set(void *state, const ev_head *head, const unsigned char *payload) {
    books_fiscal_device_set event;
    memcpy(&event, payload, sizeof event);
    venue_money_money_on_device_set(state, head, &event);
}

static const ev_fold venue_money_money_folds[] = {
    {.kind = VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, .least = sizeof(money_sales_night_figures),
     .entry = &money_sales_night_figures_entry, .fold = venue_money_money_thunk_night_figures},
    {.kind = VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, .least = sizeof(books_fiscal_device_set),
     .entry = &books_fiscal_device_set_entry, .fold = venue_money_money_thunk_device_set},
};

static const ev_selector venue_money_selectors[] = {
    {.name = "venue.money", .offset = offsetof(venue_money_state, money), .bytes = sizeof(venue_money_money),
     .folds = venue_money_money_folds,
     .fold_count = sizeof venue_money_money_folds / sizeof venue_money_money_folds[0]},
};

const ev_module venue_money_module = {
    .name = "venue.money",
    .selectors = venue_money_selectors,
    .selector_count = sizeof venue_money_selectors / sizeof venue_money_selectors[0],
    .state_bytes = sizeof(venue_money_state),
};
