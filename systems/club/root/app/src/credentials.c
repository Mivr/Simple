#include <string.h>

#include "systems/club/root/app/src/internal.h"

static const char k_cannot_read[] = "cannot read the credentials file";
static const char k_too_large[] = "the credentials file is larger than 16384 bytes";
static const char k_invalid_at[] = "the credentials file is invalid at line ";
static const char k_carriage_return[] = ": the line holds a carriage return; lines end with LF alone";
static const char k_not_key_value[] = ": the line is not KEY=VALUE with KEY of A-Z, 0-9 and _ starting with a letter";
static const char k_too_many[] = ": it has more than 48 keys";
static const char k_value_of[] = ": the value of ";
static const char k_empty[] = " is empty";
static const char k_too_long[] = " is longer than 4096 bytes";
static const char k_nul[] = " holds a NUL byte";
static const char k_the_key[] = ": the key ";
static const char k_twice[] = " is given twice";

_Static_assert(APP_CREDENTIALS_BYTES <= UINT16_MAX, "credential offsets fit 16 bits");
_Static_assert(APP_CREDENTIAL_KEY_MAX <= UINT8_MAX, "a key length fits 8 bits");

typedef struct {
    size_t from;
    size_t to;
    size_t eq;
    size_t number;
} cred_line_t;

static void put(core_buf_t *why, const char *text) {
    core_buf_put_str(why, core_str_from_cstr(text));
}

static core_str_t key_of(const app_t *a, const cred_line_t *l) {
    return (core_str_t){a->credentials_ + l->from, l->eq - l->from};
}

static bool refuse(core_buf_t *why, const cred_line_t *l, const char *detail) {
    put(why, k_invalid_at);
    core_buf_put_u64(why, l->number);
    put(why, detail);
    return false;
}

static bool refuse_key(const app_t *a, core_buf_t *why, const cred_line_t *l, const char *lead, const char *tail) {
    put(why, k_invalid_at);
    core_buf_put_u64(why, l->number);
    put(why, lead);
    core_buf_put_str(why, key_of(a, l));
    put(why, tail);
    return false;
}

static bool key_char(char c, bool first) {
    bool letter = c >= 'A' && c <= 'Z';
    return first ? letter : letter || (c >= '0' && c <= '9') || c == '_';
}

static bool find_key(const app_t *a, cred_line_t *l) {
    for (l->eq = l->from; l->eq < l->to && a->credentials_[l->eq] != '='; l->eq++) {
        if (!key_char(a->credentials_[l->eq], l->eq == l->from)) {
            return false;
        }
    }
    return l->eq < l->to && l->eq > l->from && l->eq - l->from <= APP_CREDENTIAL_KEY_MAX;
}

static bool has_byte(const app_t *a, size_t from, size_t to, char byte) {
    return from < to && memchr(a->credentials_ + from, byte, to - from) != NULL;
}

static size_t find_index(const app_t *a, core_str_t key) {
    for (size_t i = 0; i < a->n_credentials_; i++) {
        const app_credential_t *c = &a->credentials_at_[i];
        if (core_str_eq(key, (core_str_t){a->credentials_ + c->key_at, c->key_len})) {
            return i;
        }
    }
    return SIZE_MAX;
}

static bool check_value(const app_t *a, core_buf_t *why, const cred_line_t *l) {
    size_t len = l->to - l->eq - 1u;
    if (len == 0) {
        return refuse_key(a, why, l, k_value_of, k_empty);
    }
    if (len > APP_CREDENTIAL_VALUE_MAX) {
        return refuse_key(a, why, l, k_value_of, k_too_long);
    }
    if (has_byte(a, l->eq + 1u, l->to, '\0')) {
        return refuse_key(a, why, l, k_value_of, k_nul);
    }
    if (find_index(a, key_of(a, l)) != SIZE_MAX) {
        return refuse_key(a, why, l, k_the_key, k_twice);
    }
    return a->n_credentials_ < APP_CREDENTIALS_KEYS || refuse(why, l, k_too_many);
}

static bool take_line(app_t *a, core_buf_t *why, cred_line_t *l) {
    if (has_byte(a, l->from, l->to, '\r')) {
        return refuse(why, l, k_carriage_return);
    }
    if (l->from == l->to || a->credentials_[l->from] == '#') {
        return true;
    }
    if (!find_key(a, l)) {
        return refuse(why, l, k_not_key_value);
    }
    if (!check_value(a, why, l)) {
        return false;
    }
    a->credentials_at_[a->n_credentials_++] = (app_credential_t){
        (uint16_t)l->from, (uint16_t)(l->eq + 1u), (uint16_t)(l->to - l->eq - 1u), (uint8_t)(l->eq - l->from), 0};
    return true;
}

static bool take_all(app_t *a, size_t n, core_buf_t *why) {
    cred_line_t l = {0, 0, 0, 1};
    while (l.from < n) {
        const char *lf = memchr(a->credentials_ + l.from, '\n', n - l.from);
        l.to = lf == NULL ? n : (size_t)(lf - a->credentials_);
        if (!take_line(a, why, &l)) {
            return false;
        }
        l.from = l.to + 1u;
        l.number++;
    }
    return true;
}

void app_forget_credentials(app_t *a) {
    if (a == NULL) {
        return;
    }
    memset(a->credentials_, 0, sizeof a->credentials_);
    memset(a->credentials_at_, 0, sizeof a->credentials_at_);
    a->n_credentials_ = 0;
}

static app_rc_t read_file(app_t *a, ports_kfs_t dir, core_str_t name, core_buf_t *why, size_t *n) {
    ports_kfs_err_t e = dir.ops->read_all(dir.ctx, name, a->credentials_, sizeof a->credentials_, n);
    if (e == PORTS_KFS_OK) {
        return APP_OK;
    }
    put(why, e == PORTS_KFS_E_TOO_BIG ? k_too_large : k_cannot_read);
    return APP_E_CREDENTIALS;
}

app_rc_t app_load_credentials(app_t *a, ports_kfs_t dir, core_str_t name, core_buf_t *why) {
    size_t n = 0;
    app_rc_t rc;
    if (a == NULL || why == NULL || dir.ops == NULL || dir.ops->read_all == NULL) {
        return APP_E_ARG;
    }
    app_forget_credentials(a);
    rc = read_file(a, dir, name, why, &n);
    if (rc == APP_OK && (n > sizeof a->credentials_ || !take_all(a, n, why))) {
        rc = APP_E_CREDENTIALS;
    }
    if (rc != APP_OK) {
        app_forget_credentials(a);
    }
    return rc;
}

static core_str_t get_value(void *ctx, core_str_t key) {
    const app_t *a = ctx;
    size_t i = find_index(a, key);
    if (key.ptr == NULL || i == SIZE_MAX) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){a->credentials_ + a->credentials_at_[i].value_at, a->credentials_at_[i].value_len};
}

club_config_t app_config(app_t *a) {
    return (club_config_t){a, get_value};
}
