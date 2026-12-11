#include <string.h>

#include "tools/parity/outside/src/outside_internal.h"

typedef struct outside_secret {
    uint32_t service;
    const char *name;
    const char *value;
    const char *host;
} outside_secret;

static const outside_secret secrets[] = {
    {PARITY_OUTSIDE_ICASH, "ICASH_KEY", "paritycanaryicashkey4c8e1f", outside_icash_host},
    {PARITY_OUTSIDE_ICASH, "ICASH_SECRET", "paritycanaryicashsecret9d2b7a", outside_icash_host},
    {PARITY_OUTSIDE_ICASH, "ICASH_USER", "41", outside_icash_host},
    {PARITY_OUTSIDE_ICASH, "ICASH_WAREHOUSE", "7", outside_icash_host},
    {PARITY_OUTSIDE_D1, "D1_ACCOUNT", "a1b2c3d4e5f60718293a4b5c6d7e8f90", outside_d1_host},
    {PARITY_OUTSIDE_D1, "D1_DATABASE", "7d0c3f2e-91a4-4b6e-8c5d-2f1e0a9b8c7d", outside_d1_host},
    {PARITY_OUTSIDE_D1, "D1_TOKEN", "paritycanaryd1token5e7a3c", outside_d1_host},
    {PARITY_OUTSIDE_D1, "D1_MANAGE_KEY", "5f4e3d2c1b0a99887766554433221100ffeeddccbbaa00112233445566778899", outside_d1_host},
    {PARITY_OUTSIDE_VIVA, "VIVA_MERCHANT_ID", "0b7e3c1a-6d2f-4e8a-9c5b-1a2b3c4d5e6f", outside_viva_classic_host},
    {PARITY_OUTSIDE_VIVA, "VIVA_API_KEY", "paritycanaryvivakey3f9e1d", outside_viva_classic_host},
    {PARITY_OUTSIDE_VIVA, "VIVA_ACCOUNT_CLIENT_ID", "paritycanaryvivaclient7b2d4e", outside_viva_accounts_host},
    {PARITY_OUTSIDE_VIVA, "VIVA_ACCOUNT_CLIENT_SECRET", "paritycanaryvivasecret1a6c8f", outside_viva_accounts_host},
};

static const char viva_passage[] = "VIVA_TAKEN";

static const char host_suffix[] = "_HOSTS";

static void put_pair(core_buf_t *out, const char *name, const char *suffix, const char *value) {
    core_buf_put_str(out, core_str_from_cstr(name));
    core_buf_put_str(out, core_str_from_cstr(suffix));
    core_buf_put_char(out, '=');
    core_buf_put_str(out, core_str_from_cstr(value));
    core_buf_put_char(out, '\n');
}

static void put_passage(core_buf_t *out) {
    core_buf_put_str(out, core_str_from_cstr(viva_passage));
    core_buf_put_str(out, core_str_from_cstr(host_suffix));
    core_buf_put_char(out, '=');
    core_buf_put_str(out, core_str_from_cstr(outside_viva_accounts_host));
    core_buf_put_char(out, ',');
    core_buf_put_str(out, core_str_from_cstr(outside_viva_api_host));
    core_buf_put_char(out, '\n');
}

bool parity_outside_setup_venue(parity_outside_setup *setup, uint32_t services, core_str_t venue) {
    if (setup == NULL || services > PARITY_OUTSIDE_ALL || venue.len > sizeof setup->venue ||
        (venue.len > 0 && venue.ptr == NULL)) {
        return false;
    }
    memset(setup, 0, sizeof *setup);
    setup->services = services;
    if (venue.len > 0) memcpy(setup->venue, venue.ptr, venue.len);
    setup->venue_length = venue.len;
    return true;
}

bool parity_outside_credentials(core_buf_t *out, const parity_outside_setup *setup, parity_outside_form form) {
    if (out == NULL || setup == NULL || setup->venue_length > sizeof setup->venue) return false;
    for (size_t index = 0; index < sizeof secrets / sizeof secrets[0]; index++) {
        const outside_secret *secret = &secrets[index];
        if ((setup->services & secret->service) == 0) continue;
        put_pair(out, secret->name, "", secret->value);
        if (form == PARITY_OUTSIDE_NEW_FORM) put_pair(out, secret->name, host_suffix, secret->host);
    }
    if (form == PARITY_OUTSIDE_NEW_FORM && (setup->services & PARITY_OUTSIDE_VIVA) != 0) put_passage(out);
    core_buf_put_str(out, (core_str_t){setup->venue, setup->venue_length});
    return !core_buf_overflow(out);
}

core_str_t outside_canary(uint32_t index) {
    if (index >= sizeof secrets / sizeof secrets[0]) return (core_str_t){NULL, 0};
    return core_str_from_cstr(secrets[index].value);
}

uint32_t outside_canary_service(uint32_t index) {
    return index < sizeof secrets / sizeof secrets[0] ? secrets[index].service : 0;
}

core_str_t parity_outside_canary_name(uint32_t index) {
    if (index >= sizeof secrets / sizeof secrets[0]) return (core_str_t){NULL, 0};
    return core_str_from_cstr(secrets[index].name);
}

bool parity_outside_services_of(const char *text, uint32_t *services) {
    static const char digits[] = "01234567";
    if (text == NULL || services == NULL || text[0] == '\0' || text[1] != '\0') return false;
    for (uint32_t value = 1; value <= PARITY_OUTSIDE_ALL; value++) {
        if (digits[value] != text[0]) continue;
        *services = value;
        return true;
    }
    return false;
}
