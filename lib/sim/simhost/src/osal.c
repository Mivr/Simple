/* simhost cooperative osal table and host-bound accessors. */
#include "lib/sim/simhost/src/internal.h"

static const ports_osal_ops_t k_ops = {
    sh_thread_start, sh_thread_join, sh_prio_apply, sh_thread_nice, sh_mutex_init, sh_mutex_lock, sh_mutex_unlock,
    sh_mutex_destroy, sh_cond_init, sh_cond_wait, sh_cond_signal, sh_cond_broadcast, sh_cond_destroy, sh_mem_lock,
};

/* The mark of an initialised object of the given kind: an address inside the table, so no zero-filled, copied-from-
 * elsewhere or destroyed object can carry it by accident. */
const void *sh_tag(sh_kind_t kind) { return (const unsigned char *)&k_ops + kind; }

ports_osal_t simhost_osal(simhost_t *h) {
    ports_osal_t o;
    o.ops = &k_ops;
    o.ctx = h;
    return o;
}
