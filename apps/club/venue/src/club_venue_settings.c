#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/venue/club_venue.h"
#include "lib/base/core/buf.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"

static const char account_host[] = "accounts.vivapayments.com";
static const char account_client[] = "VIVA_ACCOUNT_CLIENT_ID";
static const char account_secret[] = "VIVA_ACCOUNT_CLIENT_SECRET";

static core_str_t value_of(const root_setting_job *job, uint32_t key) {
    return secrets_local(job->store, core_str_from_cstr(club_venue_key_name(key)));
}

static uint8_t refused(root_setting_job *job, club_venue_refusal refusal) {
    core_buf_t line;
    if (job->problem == NULL || !core_buf_init(&line, job->problem, job->problem_bytes)) return ROOT_SETTING_REFUSED;
    core_buf_put_str(&line, core_str_from_cstr(club_venue_key_name(refusal.key)));
    core_buf_put_char(&line, ' ');
    core_buf_put_str(&line, core_str_from_cstr(club_venue_rule_text(refusal.rule)));
    return ROOT_SETTING_REFUSED;
}

static uint8_t posted(root_setting_job *job, const void *payload, uint32_t length, bool same) {
    if (length > job->capacity || job->payload == NULL) return ROOT_SETTING_REFUSED;
    memcpy(job->payload, payload, length);
    job->length = length;
    if (job->state == NULL) return ROOT_SETTING_POST;
    return same ? ROOT_SETTING_SAME : ROOT_SETTING_POST;
}

static uint8_t make_tills(root_setting_job *job) {
    static icash_tills_set tills;
    static icash_parse_receipts_tills mapped;
    core_str_t values[CLUB_VENUE_ICASH_KEYS];
    club_venue_refusal refusal;
    for (uint32_t key = 0; key < CLUB_VENUE_ICASH_KEYS; key++) values[key] = value_of(job, VENUE_KEY_DOOR + key);
    refusal = club_venue_tills(values, &tills);
    if (refusal.rule != VENUE_OK) return refused(job, refusal);
    icash_parse_receipts_tills_from(&tills, &mapped);
    return posted(job, &tills, sizeof tills, job->state != NULL && memcmp(&mapped, job->state, sizeof mapped) == 0);
}

static uint8_t make_config(root_setting_job *job) {
    static viva_config_set config;
    static viva_parse_config mapped;
    club_venue_refusal refusal = club_venue_viva(value_of(job, VENUE_KEY_TERMINALS), value_of(job, VENUE_KEY_SALES_FROM), &config);
    if (refusal.rule != VENUE_OK) return refused(job, refusal);
    viva_parse_config_from(&config, &mapped);
    return posted(job, &config, sizeof config, job->state != NULL && memcmp(&mapped, job->state, sizeof mapped) == 0);
}

static uint8_t make_brands(root_setting_job *job) {
    static club_venue_brands brands;
    static d1_parse_brands mapped;
    core_str_t values[CLUB_VENUE_BRAND_KEYS];
    club_venue_refusal refusal;
    uint32_t row_bytes = D1_BRAND_ROW_BYTES;
    uint32_t rows_bytes;
    for (uint32_t slot = 0; slot < CLUB_VENUE_BRAND_KEYS; slot++) values[slot] = value_of(job, VENUE_KEY_BRAND_FIRST + slot);
    refusal = club_venue_brands_parse(values, &brands);
    if (refusal.rule != VENUE_OK) return refused(job, refusal);
    rows_bytes = brands.fixed.count * row_bytes;
    d1_parse_brands_from(&brands.fixed, (ev_bytes){.bytes = (const unsigned char *)brands.rows, .len = rows_bytes}, &mapped);
    return posted(job, &brands, D1_BRANDS_SET_BYTES + rows_bytes,
                  job->state != NULL && memcmp(&mapped, job->state, sizeof mapped) == 0);
}

static uint8_t make_hold(root_setting_job *job) {
    signin_hold hold = {.slots = CLUB_HOLD_SLOTS};
    const signin_pace *pace = job->state;
    return posted(job, &hold, sizeof hold, pace != NULL && pace->hold_slots == hold.slots);
}

static bool account_given(const secrets *store) {
    core_str_t host = core_str_from_cstr(account_host);
    core_str_t client = secrets_for_host(store, core_str_from_cstr(account_client), host);
    core_str_t secret = secrets_for_host(store, core_str_from_cstr(account_secret), host);
    return client.len > 0 && secret.len > 0;
}

static uint8_t make_account(root_setting_job *job) {
    viva_account_set account;
    const viva_sync_sync *sync = job->state;
    memset(&account, 0, sizeof account);
    account.keys = account_given(job->store) ? 1u : 0u;
    return posted(job, &account, sizeof account, sync != NULL && sync->account_keys == account.keys);
}

const root_setting club_settings[CLUB_SETTINGS] = {
    {.make = make_tills, .selector = "icash.tills", .state_bytes = sizeof(icash_parse_receipts_tills),
     .system = CLUB_OUTSIDE, .kind = ICASH_TILLS_SET},
    {.make = make_config, .selector = "viva.config", .state_bytes = sizeof(viva_parse_config),
     .system = CLUB_OUTSIDE, .kind = VIVA_CONFIG_SET},
    {.make = make_brands, .selector = "d1.brands", .state_bytes = sizeof(d1_parse_brands),
     .system = CLUB_OUTSIDE, .kind = D1_BRANDS_SET},
    {.make = make_hold, .selector = "signin.pace", .state_bytes = sizeof(signin_pace),
     .system = CLUB_FRONT, .kind = MCP_SIGNIN_HOLD},
    {.make = make_account, .selector = "viva.sync", .state_bytes = sizeof(viva_sync_sync),
     .system = CLUB_OUTSIDE, .kind = VIVA_ACCOUNT_SET},
};
