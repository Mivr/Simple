/* posix_fs/tests/sweep.h: the fault sweep. For one scripted operation it runs, over the fake seam:
 *   1. a clean run: status OK, the seam log equals `clean_log` exactly;
 *   2. for every seam call k of the clean log and every error in a fixed set (EIO, ENOSPC, EDQUOT, EFBIG, ENOENT,
 *      EBADF): the same run with call k failing with -err. The operation's `expect` says the promised status and the
 *      seam calls that follow the failing one (cleanup); the driver checks the status, the whole log, that no
 *      descriptor or iterator leaked and that the fake saw no misuse. close (C) and dir_end (E) are never
 *      expected to change anything (a failed close is ignored; dir_end cannot fail);
 *   3. for every k: call k fails once with -EINTR; the operation must repeat it and end exactly as the clean run,
 *      with the letter of k doubled in the log (close and dir_end excepted: no repeat).
 * `check` then inspects the state left in the fake (k == 0 for runs that must end like the clean run). */
#ifndef POSIX_FS_TESTS_SWEEP_H
#define POSIX_FS_TESTS_SWEEP_H

#include "lib/io/posix_fs/tests/kit.h"

typedef struct sw_expect_t {
    ports_kfs_err_t status;
    bool cont;         /* the run is indistinguishable from the clean run */
    const char *tail;  /* otherwise: the log is clean_log[0..k) followed by tail */
    char letter;       /* the failing call's letter */
    size_t k;          /* 1-based index of the failing call; 0 = no failure */
} sw_expect_t;

typedef struct sw_op {
    const char *name;
    const char *clean_log;
    void (*seed)(kit_rig_t *r);
    ports_kfs_err_t (*act)(kit_rig_t *r);
    void (*expect)(const struct sw_op *op, size_t k, int err, sw_expect_t *x);
    void (*check)(ctest_t *t, kit_rig_t *r, const sw_expect_t *x);
} sw_op_t;

/* The status promised for -err: NO_SPACE for ENOSPC, EDQUOT, EFBIG; E_IO otherwise. */
ports_kfs_err_t sw_map(int err);
/* Number of `letter` in clean_log[0..upto). */
size_t sw_count(const char *clean_log, size_t upto, char letter);

void sw_run(ctest_t *t, const sw_op_t *op);

#endif
