#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

typedef struct https_lookup {
    const secrets *store;
    core_str_t host;
    https_filled *filled;
    https *driver;
} https_lookup;

static const uint32_t REGION_START[HTTPS_OUTPUTS] = {0, HTTPS_PATH_REGION, HTTPS_PATH_REGION + HTTPS_AUTH_REGION};
static const uint32_t REGION_BYTES[HTTPS_OUTPUTS] = {HTTPS_PATH_REGION, HTTPS_AUTH_REGION, HTTPS_BODY_REGION};
static const uint32_t OUTPUT_MOST[HTTPS_OUTPUTS] = {CRED_PATH_MAX, CRED_AUTHORIZATION_MAX, CRED_BODY_MAX};

static core_str_t lookup_held(const void *context, core_str_t name, bool taken) {
    const https_lookup *lookup = context;
    https_filled *filled = lookup->filled;
    size_t kept = name.len < SECRETS_NAME_MAX ? name.len : SECRETS_NAME_MAX;
    if (name.ptr != NULL) memcpy(filled->name, name.ptr, kept);
    filled->name_len = (uint8_t)(name.ptr != NULL ? kept : 0u);
    if (taken) return secrets_taken_for_host(lookup->store, name, lookup->host);
    return secrets_for_host(lookup->store, name, lookup->host);
}

static core_str_t lookup_identity(const void *context, core_str_t name) {
    const https_lookup *lookup = context;
    https *driver = lookup->driver;
    core_str_t value = lookup_held(context, name, false);
    if (value.ptr != NULL && driver->identity_count < HTTPS_IDENTITIES) {
        driver->identities[driver->identity_count] = value;
        driver->identity_count++;
    }
    return value;
}

static void add_forms(cred_index *index, const https_output *output) {
    core_str_t value = core_buf_str(&output->buf);
    for (uint8_t span = 0; span < output->filled.spans && span < CRED_SEGMENTS; span++) {
        uint32_t start = output->filled.span_start[span];
        uint32_t bytes = output->filled.span_bytes[span];
        if ((output->forms & (1u << span)) == 0 || start > value.len || bytes > value.len - start) continue;
        cred_index_add(index, (core_str_t){.ptr = value.ptr + start, .len = bytes});
    }
}

static cred_rc fill_one(https *driver, https_filled *filled, core_str_t template_bytes, const cred_source *source) {
    https_output into;
    uint8_t output = filled->failed;
    cred_rc filled_rc;
    memset(&into, 0, sizeof into);
    if (!core_buf_init(&into.buf, (char *)driver->work + REGION_START[output], REGION_BYTES[output])) return CRED_MALFORMED;
    into.filled.out = &into.buf;
    into.filled.most = OUTPUT_MOST[output];
    filled_rc = cred_fill_forms(template_bytes, source, &into.filled, &into.forms);
    if (filled_rc == CRED_OK) add_forms(&driver->index, &into);
    filled->outputs[output] = core_buf_str(&into.buf);
    https_wipe(&into, sizeof into);
    return filled_rc;
}

static bool is_identity(const https *driver, core_str_t value) {
    for (uint8_t index = 0; index < driver->identity_count && index < HTTPS_IDENTITIES; index++) {
        if (driver->identities[index].ptr == value.ptr && driver->identities[index].len == value.len) return true;
    }
    return false;
}

static void add_held(https *driver, core_str_t host) {
    for (uint16_t position = 0; position < UINT16_MAX; position++) {
        core_str_t value = secrets_for_host_at(driver->config.secrets, host, position);
        if (value.ptr == NULL || value.len == 0) return;
        if (!is_identity(driver, value)) cred_index_add(&driver->index, value);
    }
}

static void forget_identities(https *driver) {
    https_wipe(driver->identities, sizeof driver->identities);
    driver->identity_count = 0;
}

static core_str_t template_of(const https_request *request, uint8_t output) {
    if (output == HTTPS_OUT_PATH) return request->path;
    return output == HTTPS_OUT_AUTH ? request->auth : request->body;
}

cred_rc https_fill(https *driver, const https_request *request, https_filled *filled) {
    https_lookup lookup = {.store = driver->config.secrets, .host = request->host, .filled = filled, .driver = driver};
    cred_source source = {.lookup = lookup_held, .context = &lookup, .identity = lookup_identity};
    memset(filled, 0, sizeof *filled);
    forget_identities(driver);
    for (filled->failed = 0; filled->failed < HTTPS_OUTPUTS; filled->failed++) {
        cred_rc filled_rc = fill_one(driver, filled, template_of(request, filled->failed), &source);
        if (filled_rc != CRED_OK) return filled_rc;
    }
    add_held(driver, request->host);
    forget_identities(driver);
    cred_index_seal(&driver->index);
    return CRED_OK;
}

bool https_index_finds(const https *driver, core_str_t text) {
    return cred_index_finds(&driver->index, text);
}

static bool number_finds(const https *driver, uint64_t number) {
    char storage[HTTPS_DECIMAL_BYTES];
    core_buf_t decimal;
    bool found;
    (void)core_buf_init(&decimal, storage, sizeof storage);
    core_buf_put_u64(&decimal, number);
    found = https_index_finds(driver, core_buf_str(&decimal));
    https_wipe(storage, sizeof storage);
    return found;
}

bool https_plain_finds(const https *driver, const cred_captured *captured) {
    for (uint8_t index = 0; index < captured->plain_count && index < CRED_PLAIN_MAX; index++) {
        uint8_t state = captured->plain_state[index];
        if (state != CRED_PLAIN_GIVEN && state != CRED_PLAIN_CUT) continue;
        if (captured->plain_text[index].len > 0 && https_index_finds(driver, captured->plain_text[index])) return true;
        if (state == CRED_PLAIN_GIVEN && number_finds(driver, captured->plain_number[index])) return true;
    }
    return false;
}
