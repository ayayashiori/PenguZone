/* shims_pthread.c - bionic pthread/semaphore/sched API on top of host pthreads
 * (POSIX on Linux, winpthreads on Windows/llvm-mingw).
 *
 * Bionic (arm64) object sizes: mutex 40, cond 48, rwlock 56, attr 56, sem 4, once 4, key 4 bytes.
 * mutex/cond/rwlock: the first 8 bytes of the guest object hold a pointer to the host object,
 * created on first use (bionic static initialisers are small integers, see below).
 * sem_t (4 bytes) uses a side table keyed by guest address. */
#include "rt.h"
#include <pthread.h>
#include <semaphore.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <time.h>

#define A(i) (c->x[i])
#define P(i) ((void *)(uintptr_t)c->x[i])
#define RET(v) (c->x[0] = (uint64_t)(int64_t)(v))
#define RET_PT(v) RET(rt_lx_errno(v))   /* pthread return codes are errno numbers */

Ctx *rt_new_thread_ctx(void);
void rt_release_thread_ctx(Ctx *c);
static pthread_mutex_t create_lock = PTHREAD_MUTEX_INITIALIZER;

static uint64_t slot_get(void *g) { return __atomic_load_n((uint64_t *)g, __ATOMIC_ACQUIRE); }
static void slot_set(void *g, uint64_t v) { __atomic_store_n((uint64_t *)g, v, __ATOMIC_RELEASE); }
#define IS_HOST(v) ((v) >= 0x10000)

/* ---------------- mutex ---------------- */
static pthread_mutex_t *mk_mutex(int type) {
    pthread_mutex_t *m = malloc(sizeof *m); pthread_mutexattr_t at; pthread_mutexattr_init(&at);
    pthread_mutexattr_settype(&at, type == 1 ? PTHREAD_MUTEX_RECURSIVE : type == 2 ? PTHREAD_MUTEX_ERRORCHECK : PTHREAD_MUTEX_NORMAL);
    pthread_mutex_init(m, &at); pthread_mutexattr_destroy(&at); return m;
}
static pthread_mutex_t *host_mutex(void *g) {
    uint64_t v = slot_get(g);
    if (IS_HOST(v)) return (pthread_mutex_t *)(uintptr_t)v;
    pthread_mutex_lock(&create_lock);
    v = slot_get(g);
    if (!IS_HOST(v)) { int type = (int)((v >> 14) & 3); v = (uint64_t)(uintptr_t)mk_mutex(type); slot_set(g, v); }
    pthread_mutex_unlock(&create_lock);
    return (pthread_mutex_t *)(uintptr_t)v;
}
/* guest mutexattr is a 'long' we own: store the type in it */
void imp_pthread_mutexattr_init(Ctx *c) { st64(A(0), 0); RET(0); }
void imp_pthread_mutexattr_destroy(Ctx *c) { RET(0); }
void imp_pthread_mutexattr_settype(Ctx *c) { st64(A(0), A(1) & 3); RET(0); }   /* bionic: NORMAL 0, RECURSIVE 1, ERRORCHECK 2 */
void imp_pthread_mutex_init(Ctx *c) {
    int type = A(1) ? (int)(ld64(A(1)) & 3) : 0;
    pthread_mutex_lock(&create_lock); slot_set(P(0), (uint64_t)(uintptr_t)mk_mutex(type)); pthread_mutex_unlock(&create_lock);
    RET(0);
}
void imp_pthread_mutex_destroy(Ctx *c) {
    uint64_t v = slot_get(P(0));
    if (IS_HOST(v)) { pthread_mutex_destroy((pthread_mutex_t *)(uintptr_t)v); free((void *)(uintptr_t)v); }
    slot_set(P(0), 0); RET(0);
}
void imp_pthread_mutex_lock(Ctx *c) { rt_wait_begin(c, "pthread_mutex_lock"); int r = pthread_mutex_lock(host_mutex(P(0))); rt_wait_end(); RET_PT(r); }
void imp_pthread_mutex_unlock(Ctx *c) { RET_PT(pthread_mutex_unlock(host_mutex(P(0)))); }
void imp_pthread_mutex_trylock(Ctx *c) { RET_PT(pthread_mutex_trylock(host_mutex(P(0)))); }
/* native helpers on a guest pthread_mutex_t (hooks that must not block on an engine lock) */
int rt_guest_mutex_trylock(uint64_t g) { return pthread_mutex_trylock(host_mutex((void *)(uintptr_t)g)); }
void rt_guest_mutex_unlock(uint64_t g) { pthread_mutex_unlock(host_mutex((void *)(uintptr_t)g)); }

/* ---------------- condition variables ---------------- */
static pthread_cond_t *host_cond(void *g) {
    uint64_t v = slot_get(g);
    if (IS_HOST(v)) return (pthread_cond_t *)(uintptr_t)v;
    pthread_mutex_lock(&create_lock);
    v = slot_get(g);
    if (!IS_HOST(v)) { pthread_cond_t *cv = malloc(sizeof *cv); pthread_cond_init(cv, NULL); v = (uint64_t)(uintptr_t)cv; slot_set(g, v); }
    pthread_mutex_unlock(&create_lock);
    return (pthread_cond_t *)(uintptr_t)v;
}
/* guest condattr (long): bit 0 = CLOCK_MONOTONIC selected */
void imp_pthread_condattr_init(Ctx *c) { st64(A(0), 0); RET(0); }
void imp_pthread_condattr_destroy(Ctx *c) { RET(0); }
void imp_pthread_condattr_setclock(Ctx *c) { st64(A(0), A(1) == 1 ? 1 : 0); RET(0); }
/* condition variables that use CLOCK_MONOTONIC are remembered in a small table */
#define MONO_MAX 4096
static uint64_t mono_cvs[MONO_MAX]; static int mono_n;
static int is_mono(uint64_t g) { for (int i = 0; i < mono_n; i++) if (mono_cvs[i] == g) return 1; return 0; }
void imp_pthread_cond_init(Ctx *c) {
    pthread_cond_t *cv = malloc(sizeof *cv); pthread_cond_init(cv, NULL);
    pthread_mutex_lock(&create_lock);
    slot_set(P(0), (uint64_t)(uintptr_t)cv);
    if (A(1) && (ld64(A(1)) & 1) && mono_n < MONO_MAX && !is_mono(A(0))) mono_cvs[mono_n++] = A(0);
    pthread_mutex_unlock(&create_lock);
    RET(0);
}
void imp_pthread_cond_destroy(Ctx *c) {
    uint64_t v = slot_get(P(0));
    if (IS_HOST(v)) { pthread_cond_destroy((pthread_cond_t *)(uintptr_t)v); free((void *)(uintptr_t)v); }
    slot_set(P(0), 0); RET(0);
}
/* ---------------- engine events (2026-12-20) ----------------
 * The engine's event: +0 manual-reset byte, +4 pthread mutex, +0x2c pthread cond, +0x5c signalled byte, +0x5d initialised byte.
 * With the mutex + cond a set cost the main thread ~10 % of its time (several job posts per frame, each one locked the event while
 * the woken workers fought for the same lock, and the broadcast released one semaphore per sleeping worker). All six functions that
 * touch an event (init 0x1709db8, destroy 0x1709e0c, set 0x1709d34, reset 0x1709d88, wait 0x1709fa0, timed wait 0x1709e34) are now
 * done here on the signalled byte itself, without a lock:
 *  - set: exchange 1. The exchange also runs when the byte is 1 already: the waiter that takes the signal later then sees
 *    everything posted before this set (a plain read here lost wake-ups on 2026-11-28).
 *  - a waiter counts itself at +0xc (inside the mutex area, whose host object is not used any more), then sleeps only while the byte
 *    is 0. After a timeout it tries once more, so a wake-up that hit a waiter timing out is not lost.
 *  - auto-reset: one waiter is woken and takes the signal; manual reset: all.
 * [perf] event_native = 0 (read at the first event, env WZM_EVENT_NATIVE) = the game's own code with pthread mutex + cond. */
#ifdef _WIN32
#include <windows.h>
static int ev_sleep(volatile uint8_t *sig, uint32_t ms) { uint8_t z = 0; return WaitOnAddress((volatile VOID *)sig, &z, 1, ms == 0xffffffffu ? INFINITE : ms); }
static void ev_wake(volatile uint8_t *sig, int all) { if (all) WakeByAddressAll((PVOID)sig); else WakeByAddressSingle((PVOID)sig); }
#else
#include <unistd.h>
#include <limits.h>
#include <sys/syscall.h>
/* a futex is a whole word: the signalled byte is its lowest byte, +0x5d..0x5f do not change after the init */
static int ev_sleep(volatile uint8_t *sig, uint32_t ms) {
    uint32_t v = __atomic_load_n((volatile uint32_t *)sig, __ATOMIC_SEQ_CST); if (v & 0xff) return 1;
    struct timespec t = { ms / 1000, (long)(ms % 1000) * 1000000 };
    return !(syscall(SYS_futex, sig, 128 /* WAIT | PRIVATE */, v, ms == 0xffffffffu ? NULL : &t, NULL, 0) && errno == ETIMEDOUT);
}
static void ev_wake(volatile uint8_t *sig, int all) { syscall(SYS_futex, sig, 129 /* WAKE | PRIVATE */, all ? INT_MAX : 1, NULL, NULL, 0); }
#endif
int rt_event_spin = 1000;   /* [perf] event_spin: pause loops a waiter polls before it blocks (0 = block at once) */
#define EV_SIG(ev) ((volatile uint8_t *)(uintptr_t)((ev) + 0x5c))
#define EV_WAITERS(ev) ((volatile uint32_t *)(uintptr_t)((ev) + 0xc))
#define EV_MANUAL(ev) (*(volatile uint8_t *)(uintptr_t)(ev) & 1)
int rt_event_native(void) {
    static int on = -1;
    if (on < 0) { extern int rt_setting_int(const char *, const char *, int); const char *e = getenv("WZM_EVENT_NATIVE"); on = e ? atoi(e) != 0 : rt_setting_int("perf", "event_native", 1) != 0;
        fprintf(stderr, "[perf] engine events: %s\n", on ? "native" : "pthread"); }
    return on;
}
void rt_guest_event_init(uint64_t ev, int manual, int set) {
    *(volatile uint32_t *)(uintptr_t)(ev + 4) = 0; *(volatile uint32_t *)(uintptr_t)(ev + 8) = 0; *EV_WAITERS(ev) = 0;
    *(volatile uint8_t *)(uintptr_t)ev = manual & 1; *(volatile uint8_t *)(uintptr_t)(ev + 0x5d) = 1;
    __atomic_store_n(EV_SIG(ev), (uint8_t)(set & 1), __ATOMIC_SEQ_CST);
}
void rt_guest_event_reset(uint64_t ev) { __atomic_exchange_n(EV_SIG(ev), 0, __ATOMIC_SEQ_CST); }
static void ev_set_pthread(uint64_t ev) {
    pthread_mutex_t *m = host_mutex((void *)(uintptr_t)(ev + 4));
    pthread_mutex_lock(m);
    if (!*EV_SIG(ev)) { *EV_SIG(ev) = 1; pthread_cond_broadcast(host_cond((void *)(uintptr_t)(ev + 0x2c))); }
    pthread_mutex_unlock(m);
}
void rt_guest_event_set(uint64_t ev) {
    if (!rt_event_native()) { ev_set_pthread(ev); return; }
    uint8_t was = __atomic_exchange_n(EV_SIG(ev), 1, __ATOMIC_SEQ_CST);
    /* already signalled: the set that did it has woken (or is about to wake) a waiter */
    if (!was && __atomic_load_n(EV_WAITERS(ev), __ATOMIC_SEQ_CST)) ev_wake(EV_SIG(ev), EV_MANUAL(ev));
}
static int ev_take(uint64_t ev) {
    if (EV_MANUAL(ev)) return __atomic_load_n(EV_SIG(ev), __ATOMIC_SEQ_CST) != 0;
    return __atomic_load_n(EV_SIG(ev), __ATOMIC_RELAXED) && __atomic_exchange_n(EV_SIG(ev), 0, __ATOMIC_SEQ_CST);
}
/* ms = 0xffffffff: no limit. Returns 1 = signalled, 0 = timed out. */
int rt_guest_event_wait_ms(Ctx *c, uint64_t ev, uint32_t ms) {
    if (ev_take(ev)) return 1;
    if (!ms) return 0;
    /* a job that arrives within the short poll is taken without either side entering the kernel */
    for (int i = rt_event_spin; i > 0; i--) {
        if (__atomic_load_n(EV_SIG(ev), __ATOMIC_ACQUIRE) && ev_take(ev)) return 1;
#if defined(__x86_64__) || defined(_M_X64)
        __builtin_ia32_pause();
#endif
    }
    struct timespec t0; if (ms != 0xffffffffu) clock_gettime(CLOCK_MONOTONIC, &t0);
    int ok = 0; uint32_t left = ms;
    rt_wait_begin(c, "event wait");
    __atomic_fetch_add(EV_WAITERS(ev), 1, __ATOMIC_SEQ_CST);
    for (;;) {
        if (ev_take(ev)) { ok = 1; break; }
        if (!left) break;
        ev_sleep(EV_SIG(ev), left);
        if (ms != 0xffffffffu) {
            struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
            int64_t el = (int64_t)(t.tv_sec - t0.tv_sec) * 1000 + (t.tv_nsec - t0.tv_nsec) / 1000000;
            left = el >= (int64_t)ms ? 0 : ms - (uint32_t)el;
        }
    }
    __atomic_fetch_sub(EV_WAITERS(ev), 1, __ATOMIC_SEQ_CST);
    rt_wait_end();
    return ok;
}
void rt_guest_event_wait(Ctx *c, uint64_t ev) {
    if (rt_event_native()) { rt_guest_event_wait_ms(c, ev, 0xffffffffu); return; }
    volatile uint8_t *sig = EV_SIG(ev);
    for (int i = rt_event_spin; i > 0 && !__atomic_load_n(sig, __ATOMIC_ACQUIRE); i--) {
#if defined(__x86_64__) || defined(_M_X64)
        __builtin_ia32_pause();
#endif
    }
    pthread_mutex_t *m = host_mutex((void *)(uintptr_t)(ev + 4));
    pthread_mutex_lock(m);
    if (!*sig) {
        pthread_cond_t *cv = host_cond((void *)(uintptr_t)(ev + 0x2c));
        rt_wait_begin(c, "event wait");
        while (!*sig) pthread_cond_wait(cv, m);
        rt_wait_end();
    }
    if (!EV_MANUAL(ev)) { *sig = 0; __atomic_thread_fence(__ATOMIC_SEQ_CST); }  /* pairs with the set's fence */
    pthread_mutex_unlock(m);
}
void imp_pthread_cond_signal(Ctx *c) { RET_PT(pthread_cond_signal(host_cond(P(0)))); }
void imp_pthread_cond_broadcast(Ctx *c) { RET_PT(pthread_cond_broadcast(host_cond(P(0)))); }
void imp_pthread_cond_wait(Ctx *c) { rt_wait_begin(c, "pthread_cond_wait"); int r = pthread_cond_wait(host_cond(P(0)), host_mutex(P(1))); rt_wait_end(); RET_PT(r); }
static struct timespec now_ts(clockid_t clk) { struct timespec t; clock_gettime(clk, &t); return t; }
void imp_pthread_cond_timedwait(Ctx *c) {
    /* guest timespec: { int64 tv_sec; int64 tv_nsec } */
    int64_t sec = (int64_t)ld64(A(2)), nsec = (int64_t)ld64(A(2) + 8);
    if (is_mono(A(0))) {   /* convert a CLOCK_MONOTONIC deadline to CLOCK_REALTIME for the host */
        struct timespec m = now_ts(CLOCK_MONOTONIC), r = now_ts(CLOCK_REALTIME);
        int64_t d = (sec - (int64_t)m.tv_sec) * 1000000000ll + (nsec - (int64_t)m.tv_nsec);
        int64_t t = (int64_t)r.tv_sec * 1000000000ll + (int64_t)r.tv_nsec + (d > 0 ? d : 0);
        sec = t / 1000000000ll; nsec = t % 1000000000ll;
    }
    struct timespec ts; ts.tv_sec = (time_t)sec; ts.tv_nsec = (long)nsec;
    rt_wait_begin(c, "pthread_cond_timedwait"); int r_ = pthread_cond_timedwait(host_cond(P(0)), host_mutex(P(1)), &ts); rt_wait_end(); RET_PT(r_);
}

/* ---------------- rwlock ---------------- */
static pthread_rwlock_t *host_rw(void *g) {
    uint64_t v = slot_get(g);
    if (IS_HOST(v)) return (pthread_rwlock_t *)(uintptr_t)v;
    pthread_mutex_lock(&create_lock);
    v = slot_get(g);
    if (!IS_HOST(v)) { pthread_rwlock_t *l = malloc(sizeof *l); pthread_rwlock_init(l, NULL); v = (uint64_t)(uintptr_t)l; slot_set(g, v); }
    pthread_mutex_unlock(&create_lock);
    return (pthread_rwlock_t *)(uintptr_t)v;
}
void imp_pthread_rwlockattr_init(Ctx *c) { st64(A(0), 0); RET(0); }
void imp_pthread_rwlockattr_destroy(Ctx *c) { RET(0); }
void imp_pthread_rwlock_init(Ctx *c) {
    pthread_rwlock_t *l = malloc(sizeof *l); pthread_rwlock_init(l, NULL);
    pthread_mutex_lock(&create_lock); slot_set(P(0), (uint64_t)(uintptr_t)l); pthread_mutex_unlock(&create_lock); RET(0);
}
void imp_pthread_rwlock_destroy(Ctx *c) {
    uint64_t v = slot_get(P(0));
    if (IS_HOST(v)) { pthread_rwlock_destroy((pthread_rwlock_t *)(uintptr_t)v); free((void *)(uintptr_t)v); }
    slot_set(P(0), 0); RET(0);
}
void imp_pthread_rwlock_rdlock(Ctx *c) { RET_PT(pthread_rwlock_rdlock(host_rw(P(0)))); }
void imp_pthread_rwlock_wrlock(Ctx *c) { RET_PT(pthread_rwlock_wrlock(host_rw(P(0)))); }
void imp_pthread_rwlock_tryrdlock(Ctx *c) { RET_PT(pthread_rwlock_tryrdlock(host_rw(P(0)))); }
void imp_pthread_rwlock_trywrlock(Ctx *c) { RET_PT(pthread_rwlock_trywrlock(host_rw(P(0)))); }
void imp_pthread_rwlock_unlock(Ctx *c) { RET_PT(pthread_rwlock_unlock(host_rw(P(0)))); }

/* ---------------- once / keys ---------------- */
void imp_pthread_once(Ctx *c) {
    int32_t *o = (int32_t *)P(0); uint64_t fn = A(1);
    int32_t st = __atomic_load_n(o, __ATOMIC_ACQUIRE);
    if (st == 2) { RET(0); return; }
    int32_t zero = 0;
    if (__atomic_compare_exchange_n(o, &zero, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        rt_call(c, fn);
        __atomic_store_n(o, 2, __ATOMIC_RELEASE);
    } else {
        while (__atomic_load_n(o, __ATOMIC_ACQUIRE) != 2) sched_yield();
    }
    RET(0);
}
#define KEY_MAX 1024
static uint64_t key_dtor[KEY_MAX]; static pthread_key_t key_host[KEY_MAX]; static int key_used[KEY_MAX];
void imp_pthread_key_create(Ctx *c) {
    pthread_mutex_lock(&create_lock);
    int k = -1; for (int i = 0; i < KEY_MAX; i++) if (!key_used[i]) { k = i; break; }
    if (k < 0) { pthread_mutex_unlock(&create_lock); RET(EAGAIN); return; }
    pthread_key_create(&key_host[k], NULL); key_dtor[k] = A(1); key_used[k] = 1;
    pthread_mutex_unlock(&create_lock);
    st32(A(0), (uint32_t)k); RET(0);
}
void imp_pthread_key_delete(Ctx *c) { int k = (int)A(0); if (k >= 0 && k < KEY_MAX && key_used[k]) { pthread_key_delete(key_host[k]); key_used[k] = 0; } RET(0); }
void imp_pthread_setspecific(Ctx *c) { int k = (int)A(0); RET(k >= 0 && k < KEY_MAX && key_used[k] ? pthread_setspecific(key_host[k], P(1)) : 22); }
void imp_pthread_getspecific(Ctx *c) { int k = (int)A(0); c->x[0] = (k >= 0 && k < KEY_MAX && key_used[k]) ? (uint64_t)(uintptr_t)pthread_getspecific(key_host[k]) : 0; }
static void run_key_dtors(Ctx *c) {
    for (int round = 0; round < 4; round++) {
        int any = 0;
        for (int k = 0; k < KEY_MAX; k++) {
            if (!key_used[k] || !key_dtor[k]) continue;
            void *v = pthread_getspecific(key_host[k]);
            if (v) { pthread_setspecific(key_host[k], NULL); c->x[0] = (uint64_t)(uintptr_t)v; rt_call(c, key_dtor[k]); any = 1; }
        }
        if (!any) break;
    }
}

/* ---------------- threads ---------------- */
/* guest pthread_attr_t (bionic): u32 flags; void *stack_base; size_t stack_size; size_t guard_size; i32 policy; i32 prio */
void imp_pthread_attr_init(Ctx *c) { memset(P(0), 0, 56); st64(A(0) + 16, 1 << 20); RET(0); }
void imp_pthread_attr_destroy(Ctx *c) { RET(0); }
void imp_pthread_attr_setdetachstate(Ctx *c) { uint32_t f = ld32(A(0)); f = A(1) ? (f | 1) : (f & ~1u); st32(A(0), f); RET(0); }
void imp_pthread_attr_setstacksize(Ctx *c) { st64(A(0) + 16, A(1)); RET(0); }
void imp_pthread_attr_setinheritsched(Ctx *c) { RET(0); }
void imp_pthread_attr_setschedpolicy(Ctx *c) { st32(A(0) + 32, (uint32_t)A(1)); RET(0); }
void imp_pthread_attr_setschedparam(Ctx *c) { st32(A(0) + 36, ld32(A(1))); RET(0); }
void imp_pthread_attr_getschedparam(Ctx *c) { st32(A(1), ld32(A(0) + 36)); RET(0); }
void imp_pthread_setschedparam(Ctx *c) { RET(0); }
void imp_sched_get_priority_max(Ctx *c) { RET(A(0) == 0 ? 0 : 99); }
void imp_sched_get_priority_min(Ctx *c) { RET(A(0) == 0 ? 0 : 1); }
void imp_sched_yield(Ctx *c) { sched_yield(); RET(0); }
void imp_sched_setaffinity(Ctx *c) { RET(0); }
void imp_sched_getaffinity(Ctx *c) {   /* report 8 CPUs */
    size_t n = (size_t)A(1); memset(P(2), 0, n); if (n) ((uint8_t *)P(2))[0] = 0xff; RET(0);
}
typedef struct { uint64_t start, arg; size_t stack; } ThreadStart;
static void *thread_tramp(void *p) {
    ThreadStart ts = *(ThreadStart *)p; free(p);
    Ctx *c = rt_new_thread_ctx();
    c->x[0] = ts.arg; c->x[30] = 0;
    rt_call(c, ts.start);
    uint64_t r = c->x[0];
    run_key_dtors(c);
    rt_release_thread_ctx(c);
    return (void *)(uintptr_t)r;
}
void imp_pthread_create(Ctx *c) {
    ThreadStart *ts = malloc(sizeof *ts); ts->start = A(2); ts->arg = A(3);
    int detached = A(1) ? (ld32(A(1)) & 1) : 0;
    pthread_attr_t at; pthread_attr_init(&at);
    /* Host stack: recompiled frames are larger than ARM ones, so threads need big stacks. Leave the size unset so the
     * thread gets the executable's default (link: --stack 256 MB): that is a *reservation*, committed on demand. A size
     * set here is passed to CreateThread as the *commit* size -- 64 MB of commit charge per thread, which made thread
     * creation fail once many threads were alive (curl: "getaddrinfo() thread failed to start"). */
    if (detached) pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_t t; int r = pthread_create(&t, &at, thread_tramp, ts);
    pthread_attr_destroy(&at);
    if (r == 0) { uint64_t h = 0; memcpy(&h, &t, sizeof t < 8 ? sizeof t : 8); st64(A(0), h); }
    else { free(ts); static int nf = 0; if (nf < 20) { nf++; fprintf(stderr, "[thread] pthread_create failed: error %d (start 0x%llx)\n", r,
           (unsigned long long)(A(2) - rt_img_base)); } }
    RET_PT(r);
}
static pthread_t to_host(uint64_t h) { pthread_t t; memset(&t, 0, sizeof t); memcpy(&t, &h, sizeof t < 8 ? sizeof t : 8); return t; }
void imp_pthread_self(Ctx *c) { pthread_t t = pthread_self(); uint64_t h = 0; memcpy(&h, &t, sizeof t < 8 ? sizeof t : 8); c->x[0] = h; }
void imp_pthread_equal(Ctx *c) { RET(A(0) == A(1)); }
void imp_pthread_join(Ctx *c) { void *rv = NULL; rt_wait_begin(c, "pthread_join"); int r = pthread_join(to_host(A(0)), &rv); rt_wait_end(); if (A(1)) st64(A(1), (uint64_t)(uintptr_t)rv); RET_PT(r); }
void imp_pthread_detach(Ctx *c) { RET_PT(pthread_detach(to_host(A(0)))); }
void imp_pthread_exit(Ctx *c) { void *rv = P(0); run_key_dtors(c); rt_release_thread_ctx(c); pthread_exit(rv); }
void imp_pthread_kill(Ctx *c) { RET(A(1) == 0 ? 0 : LX_ENOSYS); }
void imp_pthread_setname_np(Ctx *c) {   /* only a thread naming itself can be recorded */
    if (pthread_equal(to_host(A(0)), pthread_self())) rt_set_thread_name(P(1));
    RET(0);
}
void imp_pthread_getname_np(Ctx *c) { if (A(2)) strncpy(P(1), "wzm", (size_t)A(2)); RET(0); }
static int64_t next_tid = 30000;   /* only for threads the runtime did not register */
static __thread int64_t my_tid;
void imp_pthread_gettid_np(Ctx *c) {
    extern int rt_cur_thread_tid(void);
    if (!my_tid) { int t = rt_cur_thread_tid(); my_tid = t ? t : __atomic_fetch_add(&next_tid, 1, __ATOMIC_RELAXED); }
    RET(my_tid);
}
void imp_gettid(Ctx *c) { imp_pthread_gettid_np(c); }

/* ---------------- semaphores (bionic sem_t = 4 bytes) ---------------- */
#define SEM_MAX 4096
static uint64_t sem_key[SEM_MAX]; static sem_t *sem_val[SEM_MAX];
static sem_t *host_sem(uint64_t g, int create, unsigned init) {
    pthread_mutex_lock(&create_lock);
    sem_t *s = NULL; int free_i = -1;
    for (int i = 0; i < SEM_MAX; i++) { if (sem_key[i] == g) { s = sem_val[i]; break; } if (!sem_key[i] && free_i < 0) free_i = i; }
    if (!s && create && free_i >= 0) { s = malloc(sizeof *s); sem_init(s, 0, init); sem_key[free_i] = g; sem_val[free_i] = s; }
    pthread_mutex_unlock(&create_lock);
    return s;
}
void imp_sem_init(Ctx *c) { host_sem(A(0), 1, (unsigned)A(2)); RET(0); }
void imp_sem_destroy(Ctx *c) {
    pthread_mutex_lock(&create_lock);
    for (int i = 0; i < SEM_MAX; i++) if (sem_key[i] == A(0)) { sem_destroy(sem_val[i]); free(sem_val[i]); sem_key[i] = 0; break; }
    pthread_mutex_unlock(&create_lock); RET(0);
}
void imp_sem_post(Ctx *c) { sem_t *s = host_sem(A(0), 1, 0); RET(sem_post(s)); }
void imp_sem_wait(Ctx *c) { sem_t *s = host_sem(A(0), 1, 0); int r; rt_wait_begin(c, "sem_wait"); do { r = sem_wait(s); } while (r && errno == EINTR); rt_wait_end(); RET(r); }
