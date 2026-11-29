#include <string.h>

#include "systems/club/root/clubd/clubd.h"

static clubd_mode_t usage(clubd_args_t *a) {
    memset(a, 0, sizeof *a);
    a->mode = CLUBD_USAGE;
    return CLUBD_USAGE;
}

static core_str_t view(const char *s) {
    size_t n = 0;
    while (n <= CLUBD_ARG_MAX && s[n] != '\0') {
        n++;
    }
    return (core_str_t){s, n};
}

static bool is(core_str_t arg, const char *word) {
    core_str_t w = view(word);
    return arg.len == w.len && memcmp(arg.ptr, w.ptr, w.len) == 0;
}

static bool usable(core_str_t value) {
    return value.len > 0 && value.len <= CLUBD_ARG_MAX;
}

static bool parse_port(core_str_t s, uint16_t *port) {
    uint32_t v = 0;
    if (s.len == 0 || s.len > 5) {
        return false;
    }
    for (size_t i = 0; i < s.len; i++) {
        if (s.ptr[i] < '0' || s.ptr[i] > '9') {
            return false;
        }
        v = v * 10u + (uint32_t)(s.ptr[i] - '0');
    }
    if (v == 0 || v > UINT16_MAX) {
        return false;
    }
    *port = (uint16_t)v;
    return true;
}

static bool take_option(clubd_args_t *a, core_str_t option, core_str_t value) {
    if (!usable(value)) {
        return false;
    }
    if (is(option, "--dir") && a->dir == NULL) {
        a->dir = value.ptr;
        return true;
    }
    if (is(option, "--port") && a->port == 0) {
        return parse_port(value, &a->port);
    }
    if (is(option, "--credentials") && a->credentials.ptr == NULL) {
        a->credentials = value;
        return true;
    }
    if (is(option, "--origin") && a->n_origins < CLUBD_ORIGINS_MAX) {
        a->origins[a->n_origins++] = value;
        return true;
    }
    return false;
}

static bool take_file(clubd_args_t *a, core_str_t arg) {
    if (a->file.ptr != NULL || !usable(arg)) {
        return false;
    }
    a->file = arg;
    return true;
}

static bool take_all(clubd_args_t *a, int argc, const char *const *argv) {
    for (int i = 2; i < argc; i++) {
        core_str_t arg;
        if (argv[i] == NULL) {
            return false;
        }
        arg = view(argv[i]);
        if (arg.len == 0 || arg.ptr[0] != '-') {
            if (!take_file(a, arg)) {
                return false;
            }
        } else if (i + 1 >= argc || argv[i + 1] == NULL || !take_option(a, arg, view(argv[i + 1]))) {
            return false;
        } else {
            i++;
        }
    }
    return true;
}

static bool complete(const clubd_args_t *a) {
    if (a->dir == NULL) {
        return false;
    }
    if (a->mode == CLUBD_SERVE) {
        return a->port != 0 && a->file.ptr == NULL;
    }
    return a->file.ptr != NULL && a->port == 0 && a->n_origins == 0 && a->credentials.ptr == NULL;
}

clubd_mode_t clubd_parse_args(int argc, const char *const *argv, clubd_args_t *out) {
    core_str_t command;
    if (out == NULL) {
        return CLUBD_USAGE;
    }
    if (usage(out) == CLUBD_USAGE && (argc < 2 || argv == NULL || argv[1] == NULL)) {
        return CLUBD_USAGE;
    }
    command = view(argv[1]);
    if (is(command, "serve")) {
        out->mode = CLUBD_SERVE;
    } else if (is(command, "import")) {
        out->mode = CLUBD_IMPORT;
    } else {
        return CLUBD_USAGE;
    }
    return take_all(out, argc, argv) && complete(out) ? out->mode : usage(out);
}
