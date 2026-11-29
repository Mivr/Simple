/* Tests for ev.h: ev_table_check on green and red tables. Each red case is one defect in an otherwise green table. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/ev/ev.h"
#include "ctest/ctest.h"

#define NT 6u

static void fill(ev_type_t *tab) {
    static const char *const names[NT] = {"alpha", "beta", "gamma", "delta", "eps", "zeta"};
    unsigned i;
    for (i = 0; i < NT; i++) {
        tab[i].id = (uint16_t)(10u + 7u * i);
        tab[i].ver = (uint8_t)(i % 3u);
        tab[i].cls = (uint8_t)(1u + i % 3u);
        tab[i].rank = (uint8_t)(i / 2u);
        tab[i].payload = (uint16_t)(i * 14u);
        tab[i].name = names[i];
    }
}

static void t_green_tables(ctest_t *t) {
    ev_type_t tab[NT], copy[NT];
    size_t k;
    fill(tab);
    memcpy(copy, tab, sizeof tab);
    CHECK(t, ev_table_check(tab, NT));
    CHECK_EQ_MEM(t, tab, sizeof tab, copy, sizeof copy); /* not modified */
    for (k = 1; k <= NT; k++) CHECK(t, ev_table_check(tab, k)); /* every prefix, incl. one row */
    /* extremes: ids 1 and 65535, payload 0 and 72, ver 0 and 255, rank 255, all classes, unsorted ids */
    tab[0].id = 65535;
    tab[1].id = 1;
    tab[0].payload = 0;
    tab[1].payload = EV_PAYLOAD_BYTES;
    tab[0].ver = 0;
    tab[1].ver = 255;
    tab[0].rank = 255;
    tab[1].rank = 255; /* equal ranks are fine */
    tab[0].cls = EV_DURABLE;
    tab[1].cls = EV_SESSION;
    tab[2].cls = EV_EPHEMERAL;
    CHECK(t, ev_table_check(tab, NT));
}

static void t_green_names(ctest_t *t) {
    ev_type_t tab[NT];
    char a[4] = "ab", b[4] = "abc", c[4] = "a", d[4] = "Ab";
    fill(tab);
    CHECK(t, ev_table_check(tab, NT));
    tab[0].name = a; /* prefixes and case differences are distinct names */
    tab[1].name = b;
    tab[2].name = c;
    tab[3].name = d;
    CHECK(t, ev_table_check(tab, NT));
}

static void t_green_large(ctest_t *t) {
    static ev_type_t tab[300];
    static char names[300][8];
    unsigned i;
    for (i = 0; i < 300; i++) {
        names[i][0] = 'e';
        names[i][1] = (char)('a' + i / 100u);
        names[i][2] = (char)('a' + (i / 10u) % 10u);
        names[i][3] = (char)('a' + i % 10u);
        names[i][4] = 0;
        tab[i].id = (uint16_t)(i + 1u);
        tab[i].ver = 1;
        tab[i].cls = EV_DURABLE;
        tab[i].rank = 0;
        tab[i].payload = (uint16_t)(i % 73u);
        tab[i].name = names[i];
    }
    CHECK(t, ev_table_check(tab, 300));
    tab[299].id = tab[0].id; /* first and last collide */
    CHECK(t, !ev_table_check(tab, 300));
    CHECK(t, ev_table_check(tab, 299));
}

static void t_red_arguments(ctest_t *t) {
    ev_type_t tab[NT];
    fill(tab);
    CHECK(t, ev_table_check(tab, NT)); /* control */
    CHECK(t, !ev_table_check(NULL, NT));
    CHECK(t, !ev_table_check(NULL, 0));
    CHECK(t, !ev_table_check(tab, 0));
}

static void t_red_ids(ctest_t *t) {
    ev_type_t tab[NT];
    unsigned i, j;
    fill(tab);
    CHECK(t, ev_table_check(tab, NT)); /* control */
    for (i = 0; i < NT; i++) { /* id 0 is reserved, in any position */
        fill(tab);
        tab[i].id = 0;
        CHECK(t, !ev_table_check(tab, NT));
        if (i > 0) CHECK(t, ev_table_check(tab, i)); /* the rows before the bad one are fine */
    }
    for (i = 0; i < NT; i++) { /* every ordered pair of equal ids */
        for (j = 0; j < NT; j++) {
            if (i == j) continue;
            fill(tab);
            tab[j].id = tab[i].id;
            CHECK(t, !ev_table_check(tab, NT));
        }
    }
}

static void t_red_payload(ctest_t *t) {
    ev_type_t tab[NT];
    unsigned i;
    fill(tab);
    CHECK(t, ev_table_check(tab, NT)); /* control */
    for (i = 0; i < NT; i++) {
        fill(tab);
        tab[i].payload = EV_PAYLOAD_BYTES + 1;
        CHECK(t, !ev_table_check(tab, NT));
        tab[i].payload = 0xFFFF;
        CHECK(t, !ev_table_check(tab, NT));
        tab[i].payload = EV_PAYLOAD_BYTES;
        CHECK(t, ev_table_check(tab, NT));
    }
}

static void t_red_class(ctest_t *t) {
    ev_type_t tab[NT];
    static const uint8_t bad[] = {0, 4, 5, 255};
    unsigned i, k;
    fill(tab);
    CHECK(t, ev_table_check(tab, NT)); /* control */
    for (i = 0; i < NT; i++) {
        for (k = 0; k < sizeof bad; k++) {
            fill(tab);
            tab[i].cls = bad[k];
            CHECK(t, !ev_table_check(tab, NT));
        }
    }
}

static void t_red_names(ctest_t *t) {
    ev_type_t tab[NT];
    char same[8] = "alpha";
    unsigned i, j;
    fill(tab);
    CHECK(t, ev_table_check(tab, NT)); /* control */
    for (i = 0; i < NT; i++) {
        fill(tab);
        tab[i].name = NULL;
        CHECK(t, !ev_table_check(tab, NT));
        tab[i].name = "";
        CHECK(t, !ev_table_check(tab, NT));
    }
    for (i = 0; i < NT; i++) { /* equal content, different pointers, any pair */
        for (j = 0; j < NT; j++) {
            if (i == j) continue;
            fill(tab);
            tab[i].name = same;
            tab[j].name = "alpha";
            CHECK(t, !ev_table_check(tab, NT));
        }
    }
}

CTEST_SUITE("ev_table",
    {"green_tables", t_green_tables},
    {"green_names", t_green_names},
    {"green_large", t_green_large},
    {"red_arguments", t_red_arguments},
    {"red_ids", t_red_ids},
    {"red_payload", t_red_payload},
    {"red_class", t_red_class},
    {"red_names", t_red_names})
