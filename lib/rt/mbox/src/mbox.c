/* mbox: laned mailbox and latest-value slot. See mbox.h. Threads, locks and time only through ports_osal_t. */
#include "lib/rt/mbox/mbox.h"

#include <string.h>

static bool usable(const mbox_t *m) {
    return m != NULL && m->ready_;
}

static bool seam_complete(const ports_osal_ops_t *o) {
    return o->mutex_init != NULL && o->mutex_lock != NULL && o->mutex_unlock != NULL && o->mutex_destroy != NULL &&
           o->cond_init != NULL && o->cond_wait_until != NULL && o->cond_signal != NULL &&
           o->cond_broadcast != NULL && o->cond_destroy != NULL;
}

static bool mutex_complete(const ports_osal_ops_t *o) {
    return o->mutex_init != NULL && o->mutex_lock != NULL && o->mutex_unlock != NULL && o->mutex_destroy != NULL;
}

/* Lock results: a failed unlock or wake cannot be handled (the state is unspecified by the contract), so they are
 * dropped here and nowhere else. */
static void unlock_mu(const ports_osal_t *os, ports_mutex_t *mu) {
    (void)os->ops->mutex_unlock(os->ctx, mu);
}

static bool lanes_build(ring_t *rings, const mbox_lane_cfg_t *lanes, uint8_t n) {
    uint8_t i;
    for (i = 0; i < n; i++) {
        if (lanes[i].cap_pow2 > MBOX_MAX_LANE_CAP ||
            !ring_init(&rings[i], lanes[i].storage, lanes[i].cap_pow2, (uint32_t)sizeof(ev_t))) {
            return false;
        }
    }
    return true;
}

mbox_rc_t mbox_init(mbox_t *m, const ports_osal_t *os, const mbox_lane_cfg_t *lanes, uint8_t n) {
    ring_t rings[MBOX_MAX_LANES] = {{0}};
    if (m == NULL || os == NULL || os->ops == NULL || lanes == NULL || n == 0 || n > MBOX_MAX_LANES ||
        !seam_complete(os->ops) || !lanes_build(rings, lanes, n)) {
        return MBOX_ARG;
    }
    if (os->ops->mutex_init(os->ctx, &m->mu_, true, NULL) != PORTS_OS_OK) {
        return MBOX_OS;
    }
    if (os->ops->cond_init(os->ctx, &m->cv_) != PORTS_OS_OK) {
        (void)os->ops->mutex_destroy(os->ctx, &m->mu_);
        return MBOX_OS;
    }
    memcpy(m->lane_, rings, sizeof rings);
    m->os_ = os;
    m->n_ = n;
    m->closed_ = false;
    m->ready_ = true;
    return MBOX_OK;
}

mbox_rc_t mbox_post(mbox_t *m, uint8_t lane, const ev_t *e) {
    mbox_rc_t rc = MBOX_OK;
    if (!usable(m) || e == NULL || lane >= m->n_) {
        return MBOX_ARG;
    }
    if (m->os_->ops->mutex_lock(m->os_->ctx, &m->mu_) != PORTS_OS_OK) {
        return MBOX_OS;
    }
    if (m->closed_) {
        rc = MBOX_CLOSED;
    } else if (!ring_push(&m->lane_[lane], e)) {
        rc = MBOX_FULL;
    } else if (m->os_->ops->cond_signal(m->os_->ctx, &m->cv_) != PORTS_OS_OK) {
        rc = MBOX_OS;
    }
    unlock_mu(m->os_, &m->mu_);
    return rc;
}

/* Moves up to `max` events into out, lane 0 first. Called with the mutex held. */
static uint32_t drain(mbox_t *m, ev_t *out, uint32_t max) {
    uint32_t taken = 0, i;
    for (i = 0; i < m->n_; i++) {
        while (taken < max && ring_pop(&m->lane_[i], &out[taken])) {
            taken++;
        }
    }
    return taken;
}

mbox_rc_t mbox_take(mbox_t *m, uint64_t deadline_ms, ev_t *out, uint32_t max, uint32_t *n) {
    mbox_rc_t rc;
    bool timed_out = false;
    uint32_t got;
    if (n == NULL) {
        return MBOX_ARG;
    }
    *n = 0;
    if (!usable(m) || out == NULL || max == 0) {
        return MBOX_ARG;
    }
    if (m->os_->ops->mutex_lock(m->os_->ctx, &m->mu_) != PORTS_OS_OK) {
        return MBOX_OS;
    }
    for (;;) {
        got = drain(m, out, max);
        if (got > 0) {
            *n = got;
            rc = MBOX_OK;
            break;
        }
        if (m->closed_) {
            rc = MBOX_CLOSED;
            break;
        }
        if (timed_out) {
            rc = MBOX_TIMEOUT;
            break;
        }
        switch (m->os_->ops->cond_wait_until(m->os_->ctx, &m->cv_, &m->mu_, deadline_ms)) {
        case PORTS_OS_OK:
            continue;
        case PORTS_OS_E_TIMEOUT:
            timed_out = true;
            continue;
        default:
            rc = MBOX_OS;
            break;
        }
        break;
    }
    unlock_mu(m->os_, &m->mu_);
    return rc;
}

void mbox_close(mbox_t *m) {
    if (!usable(m) || m->os_->ops->mutex_lock(m->os_->ctx, &m->mu_) != PORTS_OS_OK) {
        return;
    }
    m->closed_ = true;
    (void)m->os_->ops->cond_broadcast(m->os_->ctx, &m->cv_);
    unlock_mu(m->os_, &m->mu_);
}

void mbox_destroy(mbox_t *m) {
    const ports_osal_t *os;
    if (!usable(m)) {
        return;
    }
    os = m->os_;
    (void)os->ops->mutex_destroy(os->ctx, &m->mu_);
    (void)os->ops->cond_destroy(os->ctx, &m->cv_);
    *m = (mbox_t){0};
}

/* ---- latest-value slot ---- */

static bool latest_usable(const mbox_latest_t *l) {
    return l != NULL && l->ready_;
}

mbox_rc_t mbox_latest_init(mbox_latest_t *l, const ports_osal_t *os, void *buf2, size_t size) {
    if (l == NULL || os == NULL || os->ops == NULL || buf2 == NULL || size == 0 || size > MBOX_LATEST_MAX_SIZE ||
        !mutex_complete(os->ops)) {
        return MBOX_ARG;
    }
    if (os->ops->mutex_init(os->ctx, &l->mu_, true, NULL) != PORTS_OS_OK) {
        return MBOX_OS;
    }
    l->os_ = os;
    l->buf_ = buf2;
    l->size_ = size;
    l->ver_ = 0;
    l->began_ = 0;
    l->ready_ = true;
    return MBOX_OK;
}

/* Reads the completed and the begun version counters under the lock; false if the lock failed. */
static bool latest_sample(mbox_latest_t *l, uint64_t *ver, uint64_t *began) {
    if (l->os_->ops->mutex_lock(l->os_->ctx, &l->mu_) != PORTS_OS_OK) {
        return false;
    }
    *ver = l->ver_;
    *began = l->began_;
    unlock_mu(l->os_, &l->mu_);
    return true;
}

void mbox_latest_publish(mbox_latest_t *l, const void *snap) {
    uint64_t next;
    if (!latest_usable(l) || snap == NULL ||
        l->os_->ops->mutex_lock(l->os_->ctx, &l->mu_) != PORTS_OS_OK) {
        return;
    }
    next = l->began_ + 1;
    l->began_ = next;
    unlock_mu(l->os_, &l->mu_);
    memcpy(l->buf_ + (size_t)(next & 1u) * l->size_, snap, l->size_);
    if (l->os_->ops->mutex_lock(l->os_->ctx, &l->mu_) != PORTS_OS_OK) {
        return;
    }
    l->ver_ = next;
    unlock_mu(l->os_, &l->mu_);
}

bool mbox_latest_read(mbox_latest_t *l, uint64_t seen_ver, void *out, uint64_t *ver) {
    uint64_t v, began, v_after;
    if (!latest_usable(l) || out == NULL) {
        return false;
    }
    for (;;) {
        if (!latest_sample(l, &v, &began) || v <= seen_ver) {
            return false;
        }
        memcpy(out, l->buf_ + (size_t)(v & 1u) * l->size_, l->size_);
        if (!latest_sample(l, &v_after, &began)) {
            return false;
        }
        if (began < v + 2) {
            if (ver != NULL) {
                *ver = v;
            }
            return true;
        }
    }
}

void mbox_latest_destroy(mbox_latest_t *l) {
    if (!latest_usable(l)) {
        return;
    }
    (void)l->os_->ops->mutex_destroy(l->os_->ctx, &l->mu_);
    *l = (mbox_latest_t){0};
}
