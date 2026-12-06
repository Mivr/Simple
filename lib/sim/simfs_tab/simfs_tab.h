/* lib/sim/simfs_tab/simfs_tab.h: the entry table of simfs (split from simfs): sorted file entries, name rules,
 * and the packed contents. No malloc, no globals, no clock, no recursion. Level L3. Deps: //lib/base/ports:ports (the
 * name limit, the error codes) and //lib/base/core:core (core_str_t). Not thread-safe. Reuse: simfs only.
 *
 * Layout. The caller's storage is ent_t[nfiles] (sorted by name, bytes compared as unsigned; a prefix is smaller)
 * followed by the content bytes of all files packed in entry order. `used` is the sum of the entry sizes. The module
 * keeps no other state; simfs owns durability, steps and faults. Every function trusts its arguments (indices are
 * below `count`, a name was accepted by simtab_name_err, storage is big enough); simfs validates before it calls.
 */
#ifndef SIMFS_TAB_H
#define SIMFS_TAB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

typedef struct simtab_ent_t {
    unsigned char name[PORTS_KFS_NAME_MAX];
    uint32_t size;
    uint16_t mode;
    uint8_t len;
} simtab_ent_t;

typedef struct simtab_t {
    uint32_t nfiles; /* capacity in entries */
    uint32_t count;  /* entries in use */
    simtab_ent_t *ents;
    unsigned char *data;
} simtab_t;

/* An empty table over storage: nfiles entries, then the content bytes. */
void simtab_init(simtab_t *t, void *storage, uint32_t nfiles);

/* A core_str_t with a NULL pointer and a length is invalid; NULL with length 0 is the empty string. */
bool simtab_str_bad(core_str_t s);

/* PORTS_KFS_E_ARG for a bad core_str_t, E_NAME for an invalid kfs name, else OK. */
ports_kfs_err_t simtab_name_err(core_str_t s);

/* Index of the first entry whose name is >= s (count when none); the empty s is smaller than every name. */
uint32_t simtab_first_ge(const simtab_t *t, core_str_t s);

/* true when entry i exists and its name equals s. */
bool simtab_is_at(const simtab_t *t, uint32_t i, core_str_t s);

/* Sum of the sizes of all entries. */
size_t simtab_used(const simtab_t *t);

/* Offset of the content of entry idx in the data area. */
size_t simtab_off(const simtab_t *t, uint32_t idx);

/* Content of entry i becomes its first `keep` bytes followed by p[0..n) (p may be NULL when n is 0). */
void simtab_set_data(simtab_t *t, uint32_t i, size_t keep, const void *p, size_t n);

/* Inserts an empty entry named `name` at index i (mode untouched). */
void simtab_insert(simtab_t *t, uint32_t i, core_str_t name);

/* Removes entry i and its content. */
void simtab_erase(simtab_t *t, uint32_t i);

#endif
