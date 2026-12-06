#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_bench.h"
#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"

enum { FINE = EVWIRE_OK, LINK = EVWIRE_CROSS_WITHOUT_LINK, HEARD = EVWIRE_NO_SUBSCRIBER };

static club_bench bench;
static evwire_report report;

typedef struct club_wanted {
    uint16_t from;
    uint16_t from_kind;
    uint16_t into;
    uint16_t into_kind;
    const ev_entry *entry;
} club_wanted;

static const club_wanted wanted_routes[CLUB_ROUTES] = {
    {CLUB_FRONT, MCP_CALL_REQUEST_1, CLUB_VENUE, VENUE_FOREIGN_CALL_REQUEST_1, &call_request_1_entry},
    {CLUB_FRONT, MCP_ENDPOINTS_VERDICT, CLUB_VENUE, VENUE_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry},
    {CLUB_FRONT, MCP_CALLER_ASK, CLUB_VENUE, PEOPLE_CALLER_ASK, &caller_ask_entry},
    {CLUB_VENUE, PEOPLE_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_VENUE, RESERVATIONS_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_VENUE, PEOPLE_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_VENUE, RESERVATIONS_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_VENUE, PEOPLE_CALLER_KNOWN, CLUB_FRONT, MCP_CALLER_KNOWN, &caller_known_entry},
    {CLUB_VENUE, PEOPLE_CALLER_GONE, CLUB_FRONT, MCP_CALLER_GONE, &caller_gone_entry},
    {CLUB_VENUE, PEOPLE_CALLER_REFUSED, CLUB_FRONT, MCP_CALLER_REFUSED, &caller_refused_entry},
    {CLUB_VENUE, CALENDAR_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_VENUE, STAFF_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_VENUE, FEEDBACK_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_VENUE, CALENDAR_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_VENUE, STAFF_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_VENUE, FEEDBACK_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_MONEY, MONEY_SALES_NIGHT_FIGURES, CLUB_VENUE, VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, &money_sales_night_figures_entry},
    {CLUB_MONEY, BOOKS_FISCAL_DEVICE_SET, CLUB_VENUE, VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, &books_fiscal_device_set_entry},
    {CLUB_FRONT, NOTIFY_OPENED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_OPENED, &notify_opened_entry},
    {CLUB_FRONT, NOTIFY_REJECTED, CLUB_VENUE, VENUE_FOREIGN_NOTIFY_REJECTED, &notify_rejected_entry},
    {CLUB_VENUE, VENUE_FOREIGN_NOTIFY_RAISE, CLUB_FRONT, NOTIFY_RAISE, &notify_raise_entry},
    {CLUB_VENUE, PEOPLE_ADDED, CLUB_FRONT, FRONT_FOREIGN_PEOPLE_ADDED, &people_added_entry},
    {CLUB_VENUE, PEOPLE_NAMED, CLUB_FRONT, FRONT_FOREIGN_PEOPLE_NAMED, &people_named_entry},
    {CLUB_VENUE, PEOPLE_EMAIL_SET, CLUB_FRONT, FRONT_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {CLUB_VENUE, PEOPLE_REMOVED, CLUB_FRONT, FRONT_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {CLUB_FRONT, MCP_CALL_REQUEST_2, CLUB_MONEY, MONEY_FOREIGN_CALL_REQUEST_2, &call_request_2_entry},
    {CLUB_FRONT, MCP_ENDPOINTS_VERDICT, CLUB_MONEY, MONEY_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry},
    {CLUB_VENUE, CALENDAR_EVENT_SET, CLUB_MONEY, MONEY_FOREIGN_CALENDAR_EVENT_SET, &calendar_event_set_entry},
    {CLUB_VENUE, CALENDAR_EVENT_NAMED, CLUB_MONEY, MONEY_FOREIGN_CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {CLUB_VENUE, CALENDAR_EVENT_SLUGGED, CLUB_MONEY, MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry},
    {CLUB_VENUE, CALENDAR_EVENT_REMOVED, CLUB_MONEY, MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {CLUB_VENUE, CALENDAR_EVENT_SERIES_SET, CLUB_MONEY, MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &calendar_event_series_set_entry},
    {CLUB_VENUE, PEOPLE_ADDED, CLUB_MONEY, MONEY_FOREIGN_PEOPLE_ADDED, &people_added_entry},
    {CLUB_VENUE, PEOPLE_NAMED, CLUB_MONEY, MONEY_FOREIGN_PEOPLE_NAMED, &people_named_entry},
    {CLUB_VENUE, PEOPLE_EMAIL_SET, CLUB_MONEY, MONEY_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {CLUB_VENUE, PEOPLE_REMOVED, CLUB_MONEY, MONEY_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {CLUB_VENUE, STAFF_SHIFTS_POSITION_SET, CLUB_MONEY, MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &staff_shifts_position_set_entry},
    {CLUB_VENUE, STAFF_SHIFTS_DEFAULTS_SET, CLUB_MONEY, MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, &staff_shifts_defaults_set_entry},
    {CLUB_VENUE, STAFF_SHIFTS_ROW_SET, CLUB_MONEY, MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &staff_shifts_row_set_entry},
    {CLUB_VENUE, STAFF_SHIFTS_ROW_DROPPED, CLUB_MONEY, MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, &staff_shifts_row_dropped_entry},
    {CLUB_VENUE, STAFF_SHIFTS_EVENT_FROZEN, CLUB_MONEY, MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &staff_shifts_event_frozen_entry},
    {CLUB_FRONT, NOTIFY_OPENED, CLUB_MONEY, MONEY_FOREIGN_NOTIFY_OPENED, &notify_opened_entry},
    {CLUB_FRONT, NOTIFY_REJECTED, CLUB_MONEY, MONEY_FOREIGN_NOTIFY_REJECTED, &notify_rejected_entry},
    {CLUB_MONEY, POS_GROUP_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_GROUP_SET, &pos_group_set_entry},
    {CLUB_MONEY, POS_GROUP_DROPPED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_GROUP_DROPPED, &pos_group_dropped_entry},
    {CLUB_MONEY, POS_CHANGE_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CHANGE_SET, &pos_change_set_entry},
    {CLUB_MONEY, POS_CHANGE_NAMED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CHANGE_NAMED, &pos_change_named_entry},
    {CLUB_MONEY, POS_CHANGE_APPLIED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, &pos_change_applied_entry},
    {CLUB_MONEY, POS_CHANGE_FAILED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CHANGE_FAILED, &pos_change_failed_entry},
    {CLUB_MONEY, POS_CATEGORY_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CATEGORY_SET, &pos_category_set_entry},
    {CLUB_MONEY, POS_CATEGORY_GONE, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CATEGORY_GONE, &pos_category_gone_entry},
    {CLUB_MONEY, POS_CATEGORY_CHANGE_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, &pos_category_change_set_entry},
    {CLUB_MONEY, POS_CATEGORY_APPLIED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, &pos_category_applied_entry},
    {CLUB_MONEY, POS_CATEGORY_FAILED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, &pos_category_failed_entry},
    {CLUB_MONEY, POS_CATEGORY_DROPPED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED, &pos_category_dropped_entry},
    {CLUB_MONEY, MONEY_SALES_RECEIPT_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET, &money_sales_receipt_set_entry},
    {CLUB_MONEY, MONEY_SALES_TAKEN_UP_TO, CLUB_OUTSIDE, OUTSIDE_FOREIGN_MONEY_SALES_TAKEN_UP_TO, &money_sales_taken_up_to_entry},
    {CLUB_MONEY, BANK_CARDPAY_SALE_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, &bank_cardpay_sale_set_entry},
    {CLUB_MONEY, BANK_CARDPAY_TAKEN_UP_TO, CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, &bank_cardpay_taken_up_to_entry},
    {CLUB_MONEY, BANK_WALLET_BALANCE_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, &bank_wallet_balance_set_entry},
    {CLUB_MONEY, BANK_WALLET_TXN_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, &bank_wallet_txn_set_entry},
    {CLUB_MONEY, POS_ITEM_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_ITEM_SET, &pos_item_set_entry},
    {CLUB_MONEY, POS_ITEM_GONE, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_ITEM_GONE, &pos_item_gone_entry},
    {CLUB_MONEY, POS_ITEM_DROPPED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_ITEM_DROPPED, &pos_item_dropped_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_PUT_ITEM, CLUB_MONEY, POS_PUT_ITEM, &pos_put_item_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, CLUB_MONEY, POS_PUT_ITEM_NAME, &pos_put_item_name_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_PUT_GROUP, CLUB_MONEY, POS_PUT_GROUP, &pos_put_group_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_PULL_COMPLETE, CLUB_MONEY, POS_PULL_COMPLETE, &pos_pull_complete_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_PUT_CATEGORY, CLUB_MONEY, POS_PUT_CATEGORY, &pos_put_category_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, CLUB_MONEY, POS_PUT_CATEGORY_NAME, &pos_put_category_name_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE, CLUB_MONEY, POS_CATEGORIES_COMPLETE, &pos_categories_complete_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CHANGE_DONE, CLUB_MONEY, POS_CHANGE_DONE, &pos_change_done_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CHANGE_REFUSED, CLUB_MONEY, POS_CHANGE_REFUSED, &pos_change_refused_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CATEGORY_DONE, CLUB_MONEY, POS_CATEGORY_DONE, &pos_category_done_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_POS_CATEGORY_REFUSED, CLUB_MONEY, POS_CATEGORY_REFUSED, &pos_category_refused_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, CLUB_MONEY, MONEY_SALES_PUT_RECEIPT, &money_sales_put_receipt_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_MONEY_SALES_PUT_TAKEN_UP_TO, CLUB_MONEY, MONEY_SALES_PUT_TAKEN_UP_TO, &money_sales_put_taken_up_to_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_SALE, CLUB_MONEY, BANK_CARDPAY_PUT_SALE, &bank_cardpay_put_sale_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO, CLUB_MONEY, BANK_CARDPAY_PUT_TAKEN_UP_TO, &bank_cardpay_put_taken_up_to_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BALANCE, CLUB_MONEY, BANK_WALLET_PUT_BALANCE, &bank_wallet_put_balance_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY, CLUB_MONEY, BANK_WALLET_PUT_BENEFICIARY, &bank_wallet_put_beneficiary_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY_NAME, CLUB_MONEY, BANK_WALLET_PUT_BENEFICIARY_NAME, &bank_wallet_put_beneficiary_name_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, CLUB_MONEY, BANK_WALLET_PUT_TXN, &bank_wallet_put_txn_entry},
    {CLUB_MONEY, MONEY_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_MONEY, POS_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_MONEY, BANK_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_MONEY, INVOICES_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_MONEY, BOOKS_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_MONEY, MONEY_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_MONEY, POS_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_MONEY, BANK_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_MONEY, INVOICES_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_MONEY, BOOKS_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_MONEY, MONEY_FOREIGN_NOTIFY_RAISE, CLUB_FRONT, NOTIFY_RAISE, &notify_raise_entry},
    {CLUB_FRONT, MCP_CALL_REQUEST_3, CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALL_REQUEST_3, &call_request_3_entry},
    {CLUB_FRONT, MCP_ENDPOINTS_VERDICT, CLUB_OUTSIDE, OUTSIDE_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry},
    {CLUB_VENUE, CALENDAR_EVENT_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, &calendar_event_set_entry},
    {CLUB_VENUE, CALENDAR_EVENT_NAMED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {CLUB_VENUE, CALENDAR_EVENT_SLUGGED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry},
    {CLUB_VENUE, CALENDAR_EVENT_REMOVED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {CLUB_VENUE, CALENDAR_EVENT_SERIES_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &calendar_event_series_set_entry},
    {CLUB_VENUE, CALENDAR_SERIES_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_SERIES_SET, &calendar_series_set_entry},
    {CLUB_VENUE, CALENDAR_SERIES_REMOVED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED, &calendar_series_removed_entry},
    {CLUB_VENUE, RESERVATIONS_REQUESTED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, &reservations_requested_entry},
    {CLUB_VENUE, RESERVATIONS_APPLIED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, &reservations_applied_entry},
    {CLUB_VENUE, RESERVATIONS_FAILED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_FAILED, &reservations_failed_entry},
    {CLUB_VENUE, RESERVATIONS_CHANGE_FORGOTTEN, CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, &reservations_change_forgotten_entry},
    {CLUB_VENUE, RESERVATIONS_SET, CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_SET, &reservations_set_entry},
    {CLUB_VENUE, RESERVATIONS_REMOVED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, &reservations_removed_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, CLUB_VENUE, CALENDAR_PUT_EVENT, &calendar_put_event_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_PUT_NAME, CLUB_VENUE, CALENDAR_PUT_NAME, &calendar_put_name_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG, CLUB_VENUE, CALENDAR_PUT_SLUG, &calendar_put_slug_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND, CLUB_VENUE, CALENDAR_PUT_BRAND, &calendar_put_brand_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT_SERIES, CLUB_VENUE, CALENDAR_PUT_EVENT_SERIES, &calendar_put_event_series_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, CLUB_VENUE, CALENDAR_PUT_SERIES, &calendar_put_series_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP, CLUB_VENUE, CALENDAR_DROP_EVENT_GAP, &calendar_drop_event_gap_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, CLUB_VENUE, CALENDAR_DROP_SERIES_GAP, &calendar_drop_series_gap_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_PUT, CLUB_VENUE, RESERVATIONS_PUT, &reservations_put_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED, CLUB_VENUE, RESERVATIONS_PUT_CANCELLED, &reservations_put_cancelled_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_DROP, CLUB_VENUE, RESERVATIONS_DROP, &reservations_drop_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_APPLY, CLUB_VENUE, RESERVATIONS_APPLY, &reservations_apply_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_RESERVATIONS_FAIL, CLUB_VENUE, RESERVATIONS_FAIL, &reservations_fail_entry},
    {CLUB_OUTSIDE, OUTSIDE_FOREIGN_NOTIFY_RAISE, CLUB_FRONT, NOTIFY_RAISE, &notify_raise_entry},
    {CLUB_FRONT, NOTIFY_OPENED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_NOTIFY_OPENED, &notify_opened_entry},
    {CLUB_FRONT, NOTIFY_REJECTED, CLUB_OUTSIDE, OUTSIDE_FOREIGN_NOTIFY_REJECTED, &notify_rejected_entry},
    {CLUB_OUTSIDE, SYNC_CALL_REPLY, CLUB_FRONT, MCP_CALL_REPLY, &call_reply_entry},
    {CLUB_OUTSIDE, SYNC_DECLARE_ROW, CLUB_FRONT, MCP_DECLARE_ROW, &declare_row_entry},
    {CLUB_OUTSIDE, SYNC_SIGNIN_FETCH_NOW, CLUB_FRONT, MCP_SIGNIN_FETCH_NOW, &signin_fetch_now_entry},
    {CLUB_FRONT, MCP_SIGNIN_FETCH_STATUS, CLUB_OUTSIDE, SYNC_SIGNIN_FETCH_STATUS, &signin_fetch_status_entry},
};

static const evwire_finding removed_finding[CLUB_ROUTES] = {
    LINK, LINK, FINE, HEARD, HEARD, FINE, FINE, HEARD,
    HEARD, HEARD, HEARD, HEARD, HEARD, FINE, FINE, FINE,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, HEARD, HEARD, HEARD, HEARD, HEARD,
    FINE, FINE, FINE, FINE, FINE, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, LINK, LINK, LINK,
    LINK, LINK, LINK, LINK, LINK, HEARD, FINE, HEARD,
    FINE,
};

static const uint16_t pair_routes[CLUB_SYSTEMS][CLUB_SYSTEMS] = {
    {0, 14, 13, 18},
    {2, 0, 21, 11},
    {13, 19, 0, 4},
    {5, 4, 5, 0},
};

static void check_route(ctest_t *test, uint16_t index, const club_wanted *want) {
    const ev_route *route = &club_application.routes[index];
    CHECK_EQ_U64(test, route->from, want->from);
    CHECK_EQ_U64(test, route->from_kind, want->from_kind);
    CHECK_EQ_U64(test, route->into, want->into);
    CHECK_EQ_U64(test, route->into_kind, want->into_kind);
    CHECK(test, route->entry == want->entry);
    CHECK(test, !route->backfill);
}

static void t_the_routes_are_section_2_3s(ctest_t *test) {
    CHECK_EQ_U64(test, club_application.route_count, CLUB_ROUTES);
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) check_route(test, index, &wanted_routes[index]);
}

static bool route_present(const club_wanted *want) {
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        const ev_route *route = &club_application.routes[index];
        if (route->from == want->from && route->from_kind == want->from_kind && route->into == want->into &&
            route->into_kind == want->into_kind && route->entry == want->entry) {
            return true;
        }
    }
    return false;
}

static void t_every_route_the_club_needs_is_present(ctest_t *test) {
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) CHECK(test, route_present(&wanted_routes[index]));
    CHECK_EQ_U64(test, club_application.route_count, CLUB_ROUTES);
}

static void t_the_routes_per_pair_of_systems_are_counted(ctest_t *test) {
    uint16_t counted[CLUB_SYSTEMS][CLUB_SYSTEMS] = {{0}};
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        const ev_route *route = &club_application.routes[index];
        CHECK(test, route->from < CLUB_SYSTEMS && route->into < CLUB_SYSTEMS && route->from != route->into);
        if (route->from < CLUB_SYSTEMS && route->into < CLUB_SYSTEMS) counted[route->from][route->into]++;
    }
    for (uint16_t from = 0; from < CLUB_SYSTEMS; from++) {
        for (uint16_t into = 0; into < CLUB_SYSTEMS; into++) CHECK_EQ_U64(test, counted[from][into], pair_routes[from][into]);
    }
}

static void t_each_removed_route_gives_its_finding(ctest_t *test) {
    for (uint16_t index = 0; index < CLUB_ROUTES; index++) {
        club_bench_describe(&bench);
        club_bench_remove_route(&bench, index);
        CHECK_EQ_U64(test, club_bench_check(&bench, EVWIRE_STRICT, &report), removed_finding[index]);
        CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report),
                     removed_finding[index] == EVWIRE_OK ? EVPLAN_OK : EVPLAN_WIRING);
    }
}

static bool request_routed(uint16_t from_kind, uint16_t into, const ev_entry *entry) {
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        const ev_route *route = &club_application.routes[index];
        if (route->from == CLUB_FRONT && route->from_kind == from_kind && route->into == into && route->entry == entry) {
            return true;
        }
    }
    return false;
}

static void t_each_bound_serve_slot_reaches_its_system(ctest_t *test) {
    CHECK(test, request_routed(MCP_CALL_REQUEST_1, CLUB_VENUE, &call_request_1_entry));
    CHECK(test, request_routed(MCP_CALL_REQUEST_2, CLUB_MONEY, &call_request_2_entry));
    CHECK(test, request_routed(MCP_CALL_REQUEST_3, CLUB_OUTSIDE, &call_request_3_entry));
    for (uint16_t into = 0; into < CLUB_SYSTEMS; into++) CHECK(test, !request_routed(MCP_CALL_REQUEST_4, into, &call_request_4_entry));
}

static const char *module_of(const evplan_kind *row, uint32_t nth) {
    const evplan_ref *ref = evplan_ref_at(&bench.plan, row->folds + nth);
    const evplan_instance *instance = ref == NULL ? NULL : evplan_instance_at(&bench.plan, CLUB_FRONT, ref->instance);
    return instance == NULL ? "" : instance->module->name;
}

static void t_fronts_key_fetch_folds_the_fetch_now_of_sync(ctest_t *test) {
    const evplan_kind *taken;
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    taken = evplan_kind_of(&bench.plan, CLUB_FRONT, MCP_SIGNIN_FETCH_NOW);
    CHECK(test, taken != NULL);
    if (taken == NULL) return;
    CHECK(test, taken->entry == &signin_fetch_now_entry);
    CHECK(test, (taken->flags & EVPLAN_ROUTED_IN) != 0);
    CHECK_EQ_U64(test, taken->fold_count, 1);
    if (taken->fold_count == 1) CHECK_EQ_STR(test, module_of(taken, 0), "signin.fetch");
}

CTEST_SUITE("club_routes",
            {"the_routes_are_section_2_3s", t_the_routes_are_section_2_3s},
            {"every_route_the_club_needs_is_present", t_every_route_the_club_needs_is_present},
            {"the_routes_per_pair_of_systems_are_counted", t_the_routes_per_pair_of_systems_are_counted},
            {"each_removed_route_gives_its_finding", t_each_removed_route_gives_its_finding},
            {"each_bound_serve_slot_reaches_its_system", t_each_bound_serve_slot_reaches_its_system},
            {"fronts_key_fetch_folds_the_fetch_now_of_sync", t_fronts_key_fetch_folds_the_fetch_now_of_sync})
