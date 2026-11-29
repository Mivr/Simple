#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/people/people/people.h"

enum { CHUNK_BYTES = 1 + EV_PAYLOAD_BYTES, MAX_CHUNKS = 512, SMALL_PERSON = 0x40, OTHER_VERSION = 0x80 };

static const uint16_t k_commands[4] = {PEOPLE_ADD, PEOPLE_RENAME, PEOPLE_SET_EMAIL, PEOPLE_REMOVE};

static people_slice_t g_s;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) abort();
}

static bool padded(const char *field, size_t cap) {
    const char *nul = memchr(field, 0, cap);
    size_t i;
    for (i = nul == NULL ? cap : (size_t)(nul - field); i < cap; i++) {
        if (field[i] != 0) return false;
    }
    return true;
}

static void check_person(uint32_t id) {
    const people_person_t *p = &g_s.person[id - 1u];
    core_str_t email = people_email(&g_s, id);
    require(p->id == id && (p->active == 0 || p->active == 1));
    require(p->reserved[0] == 0 && p->reserved[1] == 0 && p->reserved[2] == 0);
    require(padded(p->name, sizeof p->name) && padded(p->email, sizeof p->email));
    require(people_name_ok(people_name(&g_s, id)));
    require(email.len == 0 || people_email_ok(email));
    if (p->active == 1 && email.len > 0) require(people_by_email(&g_s, email) == id);
}

static void check_slice(void) {
    uint32_t id;
    require(g_s.n_people <= PEOPLE_CAP);
    for (id = 1; id <= g_s.n_people; id++) check_person(id);
}

static ev_t command_of(const uint8_t *chunk) {
    ev_t e;
    uint8_t selector = chunk[0];
    memset(&e, 0, sizeof e);
    e.h.type = k_commands[selector & 3u];
    e.h.ver = (selector & OTHER_VERSION) != 0 ? (uint8_t)(selector >> 2) : PEOPLE_TYPE_VERSION;
    memcpy(e.p.b, chunk + 1, EV_PAYLOAD_BYTES);
    if ((selector & SMALL_PERSON) != 0 && e.h.type != PEOPLE_ADD) {
        e.p.b[0] &= 7u;
        memset(e.p.b + 1, 0, 3);
    }
    return e;
}

static void run_one(const uint8_t *chunk) {
    const void *slices[1] = {&g_s};
    ev_t out[PEOPLE_MAX_EMIT];
    rx_emit_t emit = {out, 0, PEOPLE_MAX_EMIT};
    ev_t command = command_of(chunk);
    uint8_t i;
    people_react(slices, &command, &emit);
    require(emit.n >= 1 || command.h.ver == PEOPLE_TYPE_VERSION);
    require(emit.n <= PEOPLE_MAX_EMIT);
    for (i = 0; i < emit.n; i++) people_fold(&g_s, &out[i]);
    check_slice();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t chunk[CHUNK_BYTES];
    size_t at, n = 0;
    memset(&g_s, 0, sizeof g_s);
    for (at = 0; at < size && n < MAX_CHUNKS; at += CHUNK_BYTES, n++) {
        size_t len = size - at < CHUNK_BYTES ? size - at : CHUNK_BYTES;
        memset(chunk, 0, sizeof chunk);
        memcpy(chunk, data + at, len);
        run_one(chunk);
    }
    return 0;
}
