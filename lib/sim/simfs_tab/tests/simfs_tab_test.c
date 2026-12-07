/* Tests for simfs_tab.h: the entry table of simfs. Name rules, string validity, the sorted order (bytes unsigned, a
 * prefix is smaller), first_ge and is_at, insert, set_data, erase, offsets and used, against fixed cases and against
 * a model driven by a fixed pseudo-random sequence. Public header only (the documented layout is read directly). */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs_tab/simfs_tab.h"

#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})
#define NFILES 8u
#define DATA_CAP 1024u

/* ent_t[NFILES] followed by the content bytes; 8-byte aligned */
static uint64_t g_store[(NFILES * sizeof(simtab_ent_t) + DATA_CAP + 7u) / 8u];
static simtab_t g_t;

static void fresh(void) {
    memset(g_store, 0xA5, sizeof g_store);
    simtab_init(&g_t, g_store, NFILES);
}

/* insert as simfs does: at the first name >= name */
static uint32_t add(core_str_t name) {
    uint32_t i = simtab_first_ge(&g_t, name);
    simtab_insert(&g_t, i, name);
    return i;
}

static bool mem_eq(const void *a, const void *b, size_t n) {
    const unsigned char *x = a, *y = b;
    size_t i;
    for (i = 0; i < n; i++) {
        if (x[i] != y[i]) {
            return false;
        }
    }
    return true;
}

static bool name_is(const simtab_ent_t *e, const char *s, size_t n) { return e->len == n && mem_eq(e->name, s, n); }

static void t_init(ctest_t *t) {
    memset(g_store, 0xA5, sizeof g_store);
    simtab_init(&g_t, g_store, NFILES);
    CHECK_EQ_U64(t, g_t.nfiles, NFILES);
    CHECK_EQ_U64(t, g_t.count, 0);
    CHECK(t, (void *)g_t.ents == (void *)g_store);
    CHECK(t, (void *)g_t.data == (void *)((unsigned char *)g_store + NFILES * sizeof(simtab_ent_t)));
    CHECK_EQ_U64(t, simtab_used(&g_t), 0);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("a")), 0);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){NULL, 0}), 0);
    CHECK(t, !simtab_is_at(&g_t, 0, LIT("a")));
    CHECK(t, !simtab_is_at(&g_t, 1, LIT("a")));
    simtab_init(&g_t, g_store, 3);            /* another capacity: the data area moves */
    CHECK_EQ_U64(t, g_t.nfiles, 3);
    CHECK(t, (void *)g_t.data == (void *)((unsigned char *)g_store + 3 * sizeof(simtab_ent_t)));
    simtab_init(&g_t, g_store, 0);
    CHECK_EQ_U64(t, g_t.nfiles, 0);
    CHECK(t, (void *)g_t.data == (void *)g_store);
    CHECK_EQ_U64(t, g_t.count, 0);
}

static void t_str_bad(ctest_t *t) {
    CHECK(t, !simtab_str_bad((core_str_t){NULL, 0}));
    CHECK(t, simtab_str_bad((core_str_t){NULL, 1}));
    CHECK(t, simtab_str_bad((core_str_t){NULL, 64}));
    CHECK(t, simtab_str_bad((core_str_t){NULL, SIZE_MAX}));
    CHECK(t, !simtab_str_bad((core_str_t){"a", 0}));
    CHECK(t, !simtab_str_bad((core_str_t){"a", 1}));
    CHECK(t, !simtab_str_bad(LIT("abc")));
}

static void t_name_err_alphabet(ctest_t *t) {
    unsigned c;
    for (c = 0; c < 256; c++) {
        char one[1] = {(char)c}, mid[3] = {'a', (char)c, 'b'}, last[2] = {'a', (char)c};
        bool bad = c < 0x20 || c == 0x7f || c == '/';
        ports_kfs_err_t want = bad ? PORTS_KFS_E_NAME : PORTS_KFS_OK;
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){mid, 3}), want);
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){last, 2}), want);
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){one, 1}), c == '.' ? PORTS_KFS_E_NAME : want);   /* leading '.' */
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){last + 1, 1}), c == '.' ? PORTS_KFS_E_NAME : want);
        mid[0] = (char)c;
        mid[1] = 'a';
        CHECK_EQ_I64(t, simtab_name_err((core_str_t){mid, 3}), (c == '.' || bad) ? PORTS_KFS_E_NAME : PORTS_KFS_OK);
    }
}

static void t_name_err_ok(ctest_t *t) {
    CHECK_EQ_I64(t, simtab_name_err(LIT("a")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("file.txt")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a.")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a..")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a b")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT(" ")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("~")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err(LIT("\x80\xff")), PORTS_KFS_OK);
}

static void t_name_err_bad(ctest_t *t) {
    CHECK_EQ_I64(t, simtab_name_err(LIT("")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){NULL, 0}), PORTS_KFS_E_NAME);   /* NULL with 0: the empty string */
    CHECK_EQ_I64(t, simtab_name_err(LIT(".")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("..")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT(".a")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("/")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a/b")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a/")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a\x00" "b")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err(LIT("a\x7f")), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){NULL, 1}), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){NULL, 70}), PORTS_KFS_E_ARG);   /* ARG before NAME */
}

static char n64[65], n65[66];

static void t_name_err_len(ctest_t *t) {
    memset(n64, 'x', sizeof n64);
    memset(n65, 'x', sizeof n65);
    CHECK_EQ_U64(t, PORTS_KFS_NAME_MAX, 64);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n64, 63}), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n64, 64}), PORTS_KFS_OK);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n65, 65}), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n65, 66}), PORTS_KFS_E_NAME);
    n64[63] = '/';                                /* a bad byte in the last allowed place */
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n64, 64}), PORTS_KFS_E_NAME);
    n64[63] = 'x';
    n64[0] = '.';
    CHECK_EQ_I64(t, simtab_name_err((core_str_t){n64, 64}), PORTS_KFS_E_NAME);
}

static const char *const k_names[] = {"m", "b", "z", "a", "ab", "abc", "abd", "b\x01", "\x80", "\xff", "B", "aa", "zz", "mm", "m0"};

/* The unsigned bytewise order, a prefix smaller: expected rank of each name in a sorted copy. */
static int ord(const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b), i;
    for (i = 0; i < la && i < lb; i++) {
        if ((unsigned char)a[i] != (unsigned char)b[i]) {
            return (unsigned char)a[i] < (unsigned char)b[i] ? -1 : 1;
        }
    }
    return la == lb ? 0 : la < lb ? -1 : 1;
}

static void t_sorted_insert_and_search(ctest_t *t) {
    const char *sorted[NFILES];
    size_t n, i, j;
    fresh();
    n = 0;
    for (i = 0; i < NFILES; i++) {
        const char *nm = k_names[i];
        uint32_t at = simtab_first_ge(&g_t, (core_str_t){nm, strlen(nm)});
        size_t want = 0;
        for (j = 0; j < n; j++) {
            want += ord(sorted[j], nm) < 0;
        }
        CHECK_EQ_U64(t, at, want);
        CHECK(t, !simtab_is_at(&g_t, at, (core_str_t){nm, strlen(nm)}));   /* not there yet */
        simtab_insert(&g_t, at, (core_str_t){nm, strlen(nm)});
        for (j = n; j > want; j--) {
            sorted[j] = sorted[j - 1];
        }
        sorted[want] = nm;
        n++;
        CHECK_EQ_U64(t, g_t.count, n);
        for (j = 0; j < n; j++) {
            CHECK(t, name_is(&g_t.ents[j], sorted[j], strlen(sorted[j])));
            CHECK_EQ_U64(t, g_t.ents[j].size, 0);
        }
    }
    /* now every name, and probes around them */
    for (i = 0; i < NELEM(k_names); i++) {   /* includes names that are not in the table */
        const char *nm = k_names[i];
        size_t rank = 0;
        bool present = false;
        for (j = 0; j < n; j++) {
            rank += ord(sorted[j], nm) < 0;
            present = present || ord(sorted[j], nm) == 0;
        }
        CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){nm, strlen(nm)}), rank);
        CHECK_EQ_I64(t, simtab_is_at(&g_t, (uint32_t)rank, (core_str_t){nm, strlen(nm)}), present);
        for (j = 0; j <= n + 1; j++) {   /* is_at: only the entry with that name, only below count */
            bool eq = j < n && ord(sorted[j], nm) == 0;
            CHECK_EQ_I64(t, simtab_is_at(&g_t, (uint32_t)j, (core_str_t){nm, strlen(nm)}), eq);
        }
    }
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){NULL, 0}), 0);   /* the empty name is below every name */
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){"", 0}), 0);
    CHECK(t, !simtab_is_at(&g_t, 0, (core_str_t){"", 0}));
    CHECK(t, !simtab_is_at(&g_t, 0, (core_str_t){NULL, 0}));
}

static void fill_order(void) {
    fresh();
    add(LIT("abc"));
    add(LIT("ab"));
    add(LIT("a"));
    add(LIT("abd"));
    add(LIT("b"));
    add(LIT("\x80"));
    add(LIT("z"));
}

static void t_order_details(ctest_t *t) {
    fill_order();
    CHECK_EQ_U64(t, g_t.count, 7);
    CHECK(t, name_is(&g_t.ents[0], "a", 1));       /* a prefix is smaller */
    CHECK(t, name_is(&g_t.ents[1], "ab", 2));
    CHECK(t, name_is(&g_t.ents[2], "abc", 3));
    CHECK(t, name_is(&g_t.ents[3], "abd", 3));
    CHECK(t, name_is(&g_t.ents[4], "b", 1));
    CHECK(t, name_is(&g_t.ents[5], "z", 1));
    CHECK(t, name_is(&g_t.ents[6], "\x80", 1));    /* bytes compare as unsigned: 0x80 is above 'z' */
}

static void t_order_first_ge(ctest_t *t) {
    fill_order();
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("\x7f")), 6);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("\xff")), 7);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("\x80")), 6);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("\x80\x00")), 7);
}

static void t_order_first_ge_low(ctest_t *t) {
    fill_order();
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("0")), 0);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("a")), 0);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("a\x01")), 1);   /* between "a" and "ab" */
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("aa")), 1);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("ab")), 1);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("ab\x01")), 2);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abb")), 2);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abc")), 2);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abcd")), 3);    /* longer than "abc" with "abc" as prefix */
}

static void t_order_first_ge_high(ctest_t *t) {
    fill_order();
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abd")), 3);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("abe")), 4);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("ac")), 4);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("b")), 4);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("ba")), 5);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("y")), 5);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("z")), 5);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, LIT("za")), 6);
    CHECK(t, simtab_is_at(&g_t, 1, LIT("ab")));
    CHECK(t, !simtab_is_at(&g_t, 1, LIT("a")));        /* a prefix of the entry is not the entry */
    CHECK(t, !simtab_is_at(&g_t, 0, LIT("ab")));       /* the entry is a prefix of the name */
    CHECK(t, !simtab_is_at(&g_t, 2, LIT("abd")));      /* differs in the last byte */
    CHECK(t, !simtab_is_at(&g_t, 2, LIT("bbc")));      /* differs in the first byte */
    CHECK(t, !simtab_is_at(&g_t, 2, LIT("aac")));      /* differs in the middle */
    CHECK(t, simtab_is_at(&g_t, 6, LIT("\x80")));
    CHECK(t, !simtab_is_at(&g_t, 6, LIT("\x7f")));
    CHECK(t, !simtab_is_at(&g_t, 7, LIT("\x80")));     /* index == count */
    CHECK(t, !simtab_is_at(&g_t, 8, LIT("\x80")));
    CHECK(t, !simtab_is_at(&g_t, 100, LIT("a")));
    CHECK(t, !simtab_is_at(&g_t, UINT32_MAX, LIT("a")));
}

static char g_ka[65], g_kb[65], g_kc[65];

static void fill_long(void) {
    fresh();
    memset(g_ka, 'k', sizeof g_ka);
    memcpy(g_kb, g_ka, sizeof g_kb);
    memcpy(g_kc, g_ka, sizeof g_kc);
    g_kb[63] = 'l';
    g_kc[0] = 'j';
    add((core_str_t){g_ka, 64});
    add((core_str_t){g_kb, 64});
    add((core_str_t){g_kc, 64});
    add((core_str_t){g_ka, 63});
}

static void t_long_names(ctest_t *t) {
    fill_long();
    CHECK_EQ_U64(t, g_t.count, 4);
    CHECK(t, g_t.ents[0].len == 64 && mem_eq(g_t.ents[0].name, g_kc, 64));   /* j... */
    CHECK(t, g_t.ents[1].len == 63 && mem_eq(g_t.ents[1].name, g_ka, 63));   /* k * 63 < k * 64 */
    CHECK(t, g_t.ents[2].len == 64 && mem_eq(g_t.ents[2].name, g_ka, 64));
    CHECK(t, g_t.ents[3].len == 64 && mem_eq(g_t.ents[3].name, g_kb, 64));   /* ...l */
}

static void t_long_names_find(ctest_t *t) {
    fill_long();
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){g_ka, 64}), 2);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){g_ka, 63}), 1);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){g_ka, 62}), 1);
    CHECK_EQ_U64(t, simtab_first_ge(&g_t, (core_str_t){g_kb, 64}), 3);
    CHECK(t, simtab_is_at(&g_t, 2, (core_str_t){g_ka, 64}));
    CHECK(t, !simtab_is_at(&g_t, 2, (core_str_t){g_ka, 63}));
    CHECK(t, !simtab_is_at(&g_t, 1, (core_str_t){g_ka, 64}));
    CHECK(t, simtab_is_at(&g_t, 1, (core_str_t){g_ka, 63}));
    CHECK(t, simtab_is_at(&g_t, 3, (core_str_t){g_kb, 64}));
    CHECK(t, !simtab_is_at(&g_t, 2, (core_str_t){g_kb, 64}));
}

static void set(uint32_t i, size_t keep, const char *s) { simtab_set_data(&g_t, i, keep, s, strlen(s)); }

static bool data_is(const char *want) {
    size_t n = strlen(want);
    return simtab_used(&g_t) == n && mem_eq(g_t.data, want, n);
}

static void t_data_and_offsets(ctest_t *t) {
    fresh();
    add(LIT("c"));
    add(LIT("a"));
    add(LIT("b"));          /* a, b, c */
    CHECK_EQ_U64(t, simtab_used(&g_t), 0);
    CHECK_EQ_U64(t, simtab_off(&g_t, 0), 0);
    CHECK_EQ_U64(t, simtab_off(&g_t, 3), 0);
    set(2, 0, "CCCC");      /* the last */
    set(0, 0, "AAA");       /* the first: the others move up */
    set(1, 0, "BB");        /* the middle */
    CHECK(t, data_is("AAABBCCCC"));
    CHECK_EQ_U64(t, g_t.ents[0].size, 3);
    CHECK_EQ_U64(t, g_t.ents[1].size, 2);
    CHECK_EQ_U64(t, g_t.ents[2].size, 4);
    CHECK_EQ_U64(t, simtab_used(&g_t), 9);
    CHECK_EQ_U64(t, simtab_off(&g_t, 0), 0);
    CHECK_EQ_U64(t, simtab_off(&g_t, 1), 3);
    CHECK_EQ_U64(t, simtab_off(&g_t, 2), 5);
    CHECK_EQ_U64(t, simtab_off(&g_t, 3), 9);
    set(1, 1, "xyz");       /* keep one byte, append three: grows in the middle */
    CHECK(t, data_is("AAABxyzCCCC"));
    CHECK_EQ_U64(t, g_t.ents[1].size, 4);
    CHECK_EQ_U64(t, simtab_off(&g_t, 2), 7);
    CHECK_EQ_U64(t, simtab_used(&g_t), 11);
    set(1, 4, "");          /* keep everything, add nothing: no change */
    CHECK(t, data_is("AAABxyzCCCC"));
    simtab_set_data(&g_t, 1, 2, NULL, 0);   /* keep two bytes, p NULL with n 0: shrinks in the middle */
    CHECK(t, data_is("AAABxCCCC"));
    CHECK_EQ_U64(t, g_t.ents[1].size, 2);
    set(0, 3, "!");         /* append to the first */
    CHECK(t, data_is("AAA!BxCCCC"));
    set(2, 4, "?");         /* append to the last */
    CHECK(t, data_is("AAA!BxCCCC?"));
    set(2, 0, "");          /* emptied */
    CHECK(t, data_is("AAA!Bx"));
    CHECK_EQ_U64(t, g_t.ents[2].size, 0);
    set(0, 1, "");          /* only the first byte kept */
    CHECK(t, data_is("ABx"));
    set(0, 0, "0123456789");
    set(1, 2, "");
    CHECK(t, data_is("0123456789Bx"));
    set(0, 10, "");
    set(2, 0, "tail");
    set(1, 0, "");
    CHECK(t, data_is("0123456789tail"));
    CHECK_EQ_U64(t, g_t.ents[1].size, 0);
    CHECK_EQ_U64(t, simtab_off(&g_t, 1), 10);
    CHECK_EQ_U64(t, simtab_off(&g_t, 2), 10);
    CHECK_EQ_U64(t, simtab_off(&g_t, 3), 14);
}

static void t_big_sizes(ctest_t *t) {
    static unsigned char blob[400];
    size_t i;
    fresh();
    for (i = 0; i < sizeof blob; i++) {
        blob[i] = (unsigned char)(i * 7 + 1);
    }
    add(LIT("a"));
    add(LIT("b"));
    simtab_set_data(&g_t, 1, 0, blob, 300);   /* more than a byte can count */
    simtab_set_data(&g_t, 0, 0, blob + 100, 260);
    CHECK_EQ_U64(t, g_t.ents[0].size, 260);
    CHECK_EQ_U64(t, g_t.ents[1].size, 300);
    CHECK_EQ_U64(t, simtab_used(&g_t), 560);
    CHECK_EQ_U64(t, simtab_off(&g_t, 1), 260);
    CHECK_EQ_U64(t, simtab_off(&g_t, 2), 560);
    CHECK_EQ_MEM(t, g_t.data, 260, blob + 100, 260);
    CHECK_EQ_MEM(t, g_t.data + 260, 300, blob, 300);
    simtab_set_data(&g_t, 0, 258, blob, 2);   /* shrink 260 -> 260 with a changed tail, then shrink */
    CHECK_EQ_MEM(t, g_t.data + 258, 2, blob, 2);
    CHECK_EQ_MEM(t, g_t.data + 260, 300, blob, 300);
    simtab_set_data(&g_t, 0, 256, NULL, 0);
    CHECK_EQ_U64(t, g_t.ents[0].size, 256);
    CHECK_EQ_U64(t, simtab_off(&g_t, 1), 256);
    CHECK_EQ_MEM(t, g_t.data + 256, 300, blob, 300);
    CHECK_EQ_U64(t, simtab_used(&g_t), 556);
}

static void t_insert_and_mode(ctest_t *t) {
    fresh();
    g_t.ents[0].mode = 0xBEEF;      /* a slot not in use holds whatever it held: insert leaves the mode alone */
    simtab_insert(&g_t, 0, LIT("b"));
    CHECK_EQ_U64(t, g_t.count, 1);
    CHECK_EQ_U64(t, g_t.ents[0].mode, 0xBEEF);
    CHECK_EQ_U64(t, g_t.ents[0].size, 0);
    CHECK(t, name_is(&g_t.ents[0], "b", 1));
    g_t.ents[0].mode = 0x1111;
    g_t.ents[1].mode = 0x2222;
    simtab_insert(&g_t, 1, LIT("d"));
    g_t.ents[1].mode = 0x3333;
    set(0, 0, "BB");
    set(1, 0, "DDD");
    g_t.ents[2].mode = 0x4444;
    simtab_insert(&g_t, 0, LIT("a"));          /* in front of everything */
    CHECK_EQ_U64(t, g_t.count, 3);
    CHECK(t, name_is(&g_t.ents[0], "a", 1));
    CHECK(t, name_is(&g_t.ents[1], "b", 1));
    CHECK(t, name_is(&g_t.ents[2], "d", 1));
    CHECK_EQ_U64(t, g_t.ents[0].size, 0);
    CHECK_EQ_U64(t, g_t.ents[1].size, 2);
    CHECK_EQ_U64(t, g_t.ents[2].size, 3);
    CHECK_EQ_U64(t, g_t.ents[1].mode, 0x1111);   /* the moved entries keep their modes */
    CHECK_EQ_U64(t, g_t.ents[2].mode, 0x3333);
    CHECK(t, data_is("BBDDD"));
    simtab_insert(&g_t, 2, LIT("c"));          /* in the middle */
    CHECK_EQ_U64(t, g_t.count, 4);
    CHECK(t, name_is(&g_t.ents[2], "c", 1));
    CHECK(t, name_is(&g_t.ents[3], "d", 1));
    CHECK_EQ_U64(t, g_t.ents[3].size, 3);
    CHECK_EQ_U64(t, g_t.ents[3].mode, 0x3333);
    CHECK_EQ_U64(t, g_t.ents[1].mode, 0x1111);
    CHECK(t, data_is("BBDDD"));
    simtab_insert(&g_t, 4, LIT("e"));          /* at the end */
    CHECK_EQ_U64(t, g_t.count, 5);
    CHECK(t, name_is(&g_t.ents[4], "e", 1));
    CHECK_EQ_U64(t, g_t.ents[4].size, 0);
    CHECK_EQ_U64(t, g_t.ents[3].mode, 0x3333);
    CHECK(t, data_is("BBDDD"));
    CHECK_EQ_U64(t, simtab_off(&g_t, 4), 5);
}

static void t_erase(ctest_t *t) {
    fresh();
    add(LIT("a"));
    add(LIT("b"));
    add(LIT("c"));
    add(LIT("d"));
    set(0, 0, "AA");
    set(1, 0, "B");
    set(2, 0, "CCC");
    set(3, 0, "DDDD");
    g_t.ents[0].mode = 1;
    g_t.ents[1].mode = 2;
    g_t.ents[2].mode = 3;
    g_t.ents[3].mode = 4;
    CHECK(t, data_is("AABCCCDDDD"));
    simtab_erase(&g_t, 1);                       /* a middle entry with content */
    CHECK_EQ_U64(t, g_t.count, 3);
    CHECK(t, name_is(&g_t.ents[0], "a", 1));
    CHECK(t, name_is(&g_t.ents[1], "c", 1));
    CHECK(t, name_is(&g_t.ents[2], "d", 1));
    CHECK_EQ_U64(t, g_t.ents[1].size, 3);
    CHECK_EQ_U64(t, g_t.ents[2].size, 4);
    CHECK_EQ_U64(t, g_t.ents[0].mode, 1);
    CHECK_EQ_U64(t, g_t.ents[1].mode, 3);
    CHECK_EQ_U64(t, g_t.ents[2].mode, 4);
    CHECK(t, data_is("AACCCDDDD"));
    simtab_erase(&g_t, 2);                       /* the last */
    CHECK_EQ_U64(t, g_t.count, 2);
    CHECK(t, name_is(&g_t.ents[1], "c", 1));
    CHECK(t, data_is("AACCC"));
    simtab_erase(&g_t, 0);                       /* the first */
    CHECK_EQ_U64(t, g_t.count, 1);
    CHECK(t, name_is(&g_t.ents[0], "c", 1));
    CHECK_EQ_U64(t, g_t.ents[0].size, 3);
    CHECK_EQ_U64(t, g_t.ents[0].mode, 3);
    CHECK(t, data_is("CCC"));
    simtab_erase(&g_t, 0);                       /* the only one */
    CHECK_EQ_U64(t, g_t.count, 0);
    CHECK_EQ_U64(t, simtab_used(&g_t), 0);
    add(LIT("x"));                               /* an entry without content */
    add(LIT("y"));
    set(1, 0, "YY");
    simtab_erase(&g_t, 0);
    CHECK_EQ_U64(t, g_t.count, 1);
    CHECK(t, name_is(&g_t.ents[0], "y", 1));
    CHECK(t, data_is("YY"));
}

static void t_full_table(ctest_t *t) {
    char nm[NFILES][1];
    uint32_t i;
    fresh();
    for (i = 0; i < NFILES; i++) {   /* insert in reverse order, one byte of content each, until the table is full */
        nm[i][0] = (char)('a' + (NFILES - 1 - i));
        add((core_str_t){nm[i], 1});
        set(simtab_first_ge(&g_t, (core_str_t){nm[i], 1}), 0, "#");
    }
    CHECK_EQ_U64(t, g_t.count, NFILES);
    for (i = 0; i < NFILES; i++) {
        CHECK(t, name_is(&g_t.ents[i], &(char){(char)('a' + i)}, 1));
        CHECK_EQ_U64(t, g_t.ents[i].size, 1);
        CHECK_EQ_U64(t, simtab_off(&g_t, i), i);
    }
    CHECK_EQ_U64(t, simtab_used(&g_t), NFILES);
    for (i = 0; i < NFILES; i++) {
        simtab_erase(&g_t, 0);
        CHECK_EQ_U64(t, g_t.count, NFILES - 1 - i);
        CHECK_EQ_U64(t, simtab_used(&g_t), NFILES - 1 - i);
    }
}

/* ---- a model driven by a fixed pseudo-random sequence ---- */

#define MN 4u   /* name bytes at most */
#define MD 48u  /* content bytes at most per file */
typedef struct model_t {
    unsigned char name[NFILES][MN];
    size_t nlen[NFILES];
    unsigned char data[NFILES][MD];
    size_t size[NFILES];
    uint16_t mode[NFILES];
    size_t count;
} model_t;

static model_t g_m;

static int mcmp(const unsigned char *a, size_t la, const unsigned char *b, size_t lb) {
    size_t i;
    for (i = 0; i < la && i < lb; i++) {
        if (a[i] != b[i]) {
            return a[i] < b[i] ? -1 : 1;
        }
    }
    return la == lb ? 0 : la < lb ? -1 : 1;
}

static size_t m_ge(const unsigned char *nm, size_t n) {
    size_t i = 0;
    while (i < g_m.count && mcmp(g_m.name[i], g_m.nlen[i], nm, n) < 0) {
        i++;
    }
    return i;
}

static uint64_t g_rng = 88172645463325252ull;
static uint32_t rnd(uint32_t n) {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return (uint32_t)((g_rng >> 11) % n);
}

static void check_model(ctest_t *t) {
    size_t i, off = 0, total = 0;
    CHECK_EQ_U64(t, g_t.count, g_m.count);
    for (i = 0; i < g_m.count && i < NFILES; i++) {
        CHECK_EQ_U64(t, g_t.ents[i].len, g_m.nlen[i]);
        CHECK_EQ_MEM(t, g_t.ents[i].name, g_m.nlen[i], g_m.name[i], g_m.nlen[i]);
        CHECK_EQ_U64(t, g_t.ents[i].size, g_m.size[i]);
        CHECK_EQ_U64(t, g_t.ents[i].mode, g_m.mode[i]);
        CHECK_EQ_U64(t, simtab_off(&g_t, (uint32_t)i), off);
        CHECK_EQ_MEM(t, g_t.data + off, g_m.size[i], g_m.data[i], g_m.size[i]);
        CHECK(t, simtab_is_at(&g_t, (uint32_t)i, (core_str_t){(const char *)g_m.name[i], g_m.nlen[i]}));
        off += g_m.size[i];
        total += g_m.size[i];
    }
    CHECK_EQ_U64(t, simtab_off(&g_t, (uint32_t)g_m.count), total);
    CHECK_EQ_U64(t, simtab_used(&g_t), total);
}

static void t_model(ctest_t *t) {
    static const unsigned char alpha[] = {'a', 'b', 0x80, 0xff, 'A'};
    unsigned step;
    fresh();
    memset(&g_m, 0, sizeof g_m);
    for (step = 0; step < 3000; step++) {
        uint32_t op = rnd(10);
        if (op < 4 && g_m.count < NFILES) {                      /* add a name that is not there yet */
            unsigned char nm[MN];
            size_t n = 1 + rnd(MN), i, at;
            core_str_t s;
            for (i = 0; i < n; i++) {
                nm[i] = alpha[rnd(sizeof alpha)];
            }
            at = m_ge(nm, n);
            s = (core_str_t){(const char *)nm, n};
            CHECK_EQ_U64(t, simtab_first_ge(&g_t, s), at);
            if (at < g_m.count && mcmp(g_m.name[at], g_m.nlen[at], nm, n) == 0) {
                CHECK(t, simtab_is_at(&g_t, (uint32_t)at, s));
                continue;
            }
            CHECK(t, !simtab_is_at(&g_t, (uint32_t)at, s));
            simtab_insert(&g_t, (uint32_t)at, s);
            g_t.ents[at].mode = (uint16_t)(1 + rnd(60000));
            for (i = g_m.count; i > at; i--) {
                memcpy(g_m.name[i], g_m.name[i - 1], MN);
                g_m.nlen[i] = g_m.nlen[i - 1];
                memcpy(g_m.data[i], g_m.data[i - 1], MD);
                g_m.size[i] = g_m.size[i - 1];
                g_m.mode[i] = g_m.mode[i - 1];
            }
            memcpy(g_m.name[at], nm, n);
            g_m.nlen[at] = n;
            g_m.size[at] = 0;
            g_m.mode[at] = g_t.ents[at].mode;
            g_m.count++;
        } else if (op < 8 && g_m.count > 0) {                    /* rewrite the content of one file */
            size_t i = rnd((uint32_t)g_m.count), keep = rnd((uint32_t)g_m.size[i] + 1u), n = rnd(MD - (uint32_t)keep + 1u), k;
            unsigned char fill[MD];
            for (k = 0; k < n; k++) {
                fill[k] = (unsigned char)rnd(256);
            }
            simtab_set_data(&g_t, (uint32_t)i, keep, n == 0 && rnd(2) == 0 ? NULL : fill, n);
            memcpy(g_m.data[i] + keep, fill, n);
            g_m.size[i] = keep + n;
        } else if (g_m.count > 0) {                              /* remove one file */
            size_t i = rnd((uint32_t)g_m.count), k;
            simtab_erase(&g_t, (uint32_t)i);
            for (k = i; k + 1 < g_m.count; k++) {
                memcpy(g_m.name[k], g_m.name[k + 1], MN);
                g_m.nlen[k] = g_m.nlen[k + 1];
                memcpy(g_m.data[k], g_m.data[k + 1], MD);
                g_m.size[k] = g_m.size[k + 1];
                g_m.mode[k] = g_m.mode[k + 1];
            }
            g_m.count--;
        }
        check_model(t);
    }
}

CTEST_SUITE("simfs_tab",
    {"init", t_init},
    {"str_bad", t_str_bad},
    {"name_err_alphabet", t_name_err_alphabet},
    {"name_err_ok", t_name_err_ok},
    {"name_err_bad", t_name_err_bad},
    {"name_err_len", t_name_err_len},
    {"sorted_insert_and_search", t_sorted_insert_and_search},
    {"order_details", t_order_details},
    {"order_first_ge", t_order_first_ge},
    {"order_first_ge_low", t_order_first_ge_low},
    {"order_first_ge_high", t_order_first_ge_high},
    {"long_names", t_long_names},
    {"long_names_find", t_long_names_find},
    {"data_and_offsets", t_data_and_offsets},
    {"big_sizes", t_big_sizes},
    {"insert_and_mode", t_insert_and_mode},
    {"erase", t_erase},
    {"full_table", t_full_table},
    {"model", t_model})
