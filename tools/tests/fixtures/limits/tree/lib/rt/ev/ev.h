#pragma once
/* The old runtime: exempt until it is restyled. */
#define EV_OLD_MAX(a, b) ((a) > (b) ? (a) : (b))

int ev_apply(int id, int ok);
