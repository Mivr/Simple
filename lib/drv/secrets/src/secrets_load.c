#include "lib/drv/secrets/src/secrets_internal.h"

enum { ECHO_ANY_MIN = 8, ECHO_HEX_MIN = 10, ECHO_DIGITS_MIN = 12 };

static const char short_lead[] = "the secret ";
static const char short_tail[] = " is shorter than the echo check's minimum; answers are not searched for it\n";

typedef struct secrets_reading {
    ports_kfs_t dir;
    core_str_t file;
    core_buf_t *why;
    size_t len;
} secrets_reading;

static bool decimal_digit(char byte) { return byte >= '0' && byte <= '9'; }

static bool hex_digit(char byte) {
    return decimal_digit(byte) || (byte >= 'a' && byte <= 'f') || (byte >= 'A' && byte <= 'F');
}

static bool every_byte(core_str_t value, bool (*holds)(char)) {
    for (size_t index = 0; index < value.len; index++) {
        if (!holds(value.ptr[index])) {
            return false;
        }
    }
    return true;
}

static size_t echo_minimum(core_str_t value) {
    if (every_byte(value, decimal_digit)) {
        return ECHO_DIGITS_MIN;
    }
    return every_byte(value, hex_digit) ? ECHO_HEX_MIN : ECHO_ANY_MIN;
}

static bool short_and_sent(const credfile *index, core_str_t name) {
    core_str_t value = credfile_value(index, name);
    return value.ptr != NULL && value.len < echo_minimum(value) && credfile_hosts_of(index, name).count > 0;
}

static void put_short_line(core_buf_t *why, core_str_t name) {
    size_t start = core_buf_len(why);
    core_buf_put_str(why, core_str_from_cstr(short_lead));
    core_buf_put_str(why, name);
    core_buf_put_str(why, core_str_from_cstr(short_tail));
    if (core_buf_overflow(why)) {
        core_buf_truncate(why, start);
    }
}

static void name_short_secrets(const credfile *index, core_buf_t *why) {
    for (uint32_t position = 0; position < index->count && position < CREDFILE_KEYS; position++) {
        const credfile_entry *entry = &index->entry[position];
        core_str_t name = {index->bytes + entry->key_at, entry->key_len};
        if (entry->kind == CREDFILE_SECRET && short_and_sent(index, name)) {
            put_short_line(why, name);
        }
    }
}

static secrets_rc read_file(secrets *store, secrets_reading *reading) {
    ports_kfs_err_t result =
        reading->dir.ops->read_all(reading->dir.ctx, reading->file, store->bytes, sizeof store->bytes, &reading->len);
    if (result == PORTS_KFS_OK && reading->len <= sizeof store->bytes) {
        return SECRETS_OK;
    }
    if (result == PORTS_KFS_OK || result == PORTS_KFS_E_TOO_BIG) {
        credfile_put_too_large(reading->why);
    } else {
        credfile_put_unreadable(reading->why);
    }
    return SECRETS_E_FILE;
}

static secrets_rc read_and_parse(secrets *store, secrets_reading *reading) {
    core_str_t bytes;
    if (read_file(store, reading) != SECRETS_OK) {
        return SECRETS_E_FILE;
    }
    bytes = (core_str_t){store->bytes, reading->len};
    return credfile_parse(&store->index, bytes, reading->why) == CREDFILE_OK ? SECRETS_OK : SECRETS_E_FILE;
}

static bool arguments_ok(ports_kfs_t dir, core_str_t file, const core_buf_t *why) {
    return why != NULL && dir.ops != NULL && dir.ops->read_all != NULL && secrets_view_ok(file);
}

secrets_rc secrets_load(secrets *store, ports_kfs_t dir, core_str_t file, core_buf_t *why) {
    secrets_reading reading = {dir, file, why, 0};
    if (store == NULL) {
        return SECRETS_E_ARG;
    }
    secrets_forget(store);
    if (!arguments_ok(dir, file, why)) {
        return SECRETS_E_ARG;
    }
    if (read_and_parse(store, &reading) != SECRETS_OK) {
        secrets_forget(store);
        return SECRETS_E_FILE;
    }
    name_short_secrets(&store->index, why);
    return SECRETS_OK;
}
