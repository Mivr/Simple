#include "lib/fmt/credfile/src/credfile_internal.h"

typedef struct credfile_text {
    const char *lead;
    const char *tail;
} credfile_text;

static const char cannot_read[] = "cannot read the credentials file";
static const char too_large[] = "the credentials file is larger than 16384 bytes";
static const char invalid_at[] = "the credentials file is invalid at line ";

static const credfile_text texts[CREDFILE_WHY_COUNT] = {
    [CREDFILE_WHY_CARRIAGE_RETURN] = {": the line holds a carriage return; lines end with LF alone", ""},
    [CREDFILE_WHY_NOT_KEY_VALUE] = {": the line is not KEY=VALUE with KEY of A-Z, 0-9 and _ starting with a letter", ""},
    [CREDFILE_WHY_TOO_MANY] = {": it has more than 48 keys", ""},
    [CREDFILE_WHY_EMPTY] = {": the value of ", " is empty"},
    [CREDFILE_WHY_TOO_LONG] = {": the value of ", " is longer than 4096 bytes"},
    [CREDFILE_WHY_NUL] = {": the value of ", " holds a NUL byte"},
    [CREDFILE_WHY_TWICE] = {": the key ", " is given twice"},
    [CREDFILE_WHY_HOSTS_MORE] = {": ", " names more than 4 hosts"},
    [CREDFILE_WHY_HOST_EMPTY] = {": ", " names an empty host"},
    [CREDFILE_WHY_HOST_BAD] = {": ", " names a host that is not 1 to 253 bytes of a-z, 0-9, . and - with no . or - at either end"},
    [CREDFILE_WHY_HOST_TWICE] = {": ", " names a host twice"},
    [CREDFILE_WHY_UNBOUND] = {": ", " binds a name that is not a secret of the file"},
    [CREDFILE_WHY_TAKES_TWICE] = {": ", " takes from a host that an earlier passage takes from"},
    [CREDFILE_WHY_PASSES_TWICE] = {": ", " passes to a host that an earlier passage passes to"},
};

static void put_text(core_buf_t *why, const char *text) { core_buf_put_str(why, core_str_from_cstr(text)); }

void credfile_refuse(core_buf_t *why, const credfile_place *place, credfile_why reason) {
    const credfile_text *text = &texts[reason];
    put_text(why, invalid_at);
    core_buf_put_u64(why, place->number);
    put_text(why, text->lead);
    core_buf_put_str(why, place->key);
    put_text(why, text->tail);
}

void credfile_put_unreadable(core_buf_t *why) { put_text(why, cannot_read); }

void credfile_put_too_large(core_buf_t *why) { put_text(why, too_large); }
