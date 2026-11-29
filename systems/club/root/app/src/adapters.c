#include <string.h>

#include "systems/club/root/app/src/internal.h"
#include "systems/club/root/app/src/registry.h"

enum { SESSION_ALIGN = 64 };

static size_t round_up(size_t n) {
    return (n + SESSION_ALIGN - 1u) / SESSION_ALIGN * SESSION_ALIGN;
}

static bool adapter_complete(const app_t *a, const club_adapter_t *ad) {
    return ad != NULL && ad->name != NULL && ad->build != NULL && ad->parse != NULL && ad->status != NULL &&
           hub_slice(&a->hub_, ad->sync_slice) != NULL;
}

static bool id_unique(size_t upto, uint8_t id) {
    for (size_t i = 0; i < upto; i++) {
        if (app_adapters[i]->id == id) {
            return false;
        }
    }
    return true;
}

static bool carve(app_t *a, size_t index, size_t *at) {
    size_t bytes = round_up(app_adapters[index]->session_bytes);
    if (app_adapters[index]->session_bytes > APP_SESSION_BYTES || bytes > APP_SESSION_BYTES - *at) {
        return false;
    }
    a->session_at_[index] = *at;
    memset(a->sessions_ + *at, 0, bytes);
    *at += bytes;
    return true;
}

app_rc_t app_open_adapters(app_t *a) {
    size_t at = 0;
    if (app_n_adapters > APP_ADAPTERS_MAX) {
        return APP_E_ADAPTERS;
    }
    for (size_t i = 0; i < app_n_adapters; i++) {
        if (!adapter_complete(a, app_adapters[i]) || !id_unique(i, app_adapters[i]->id) || !carve(a, i, &at)) {
            return APP_E_ADAPTERS;
        }
    }
    return APP_OK;
}

const club_adapter_t *app_adapter_by_id(uint8_t id, size_t *index) {
    for (size_t i = 0; i < app_n_adapters && i < APP_ADAPTERS_MAX; i++) {
        if (app_adapters[i] != NULL && app_adapters[i]->id == id) {
            *index = i;
            return app_adapters[i];
        }
    }
    return NULL;
}

void *app_session(app_t *a, size_t index) {
    return a->sessions_ + a->session_at_[index];
}
