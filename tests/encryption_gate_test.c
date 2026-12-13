#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>

#include "encryption_gate.h"
#include "mount_paths.h"

static garlic_gate_t admission = GARLIC_GATE_INITIALIZER;
static garlic_gate_t native = GARLIC_GATE_INITIALIZER;
static atomic_int peak_pipeline, peak_native, completed;
static int admission_limit = 2, native_limit = 1;
static atomic_int shutdown_ready;

static void peak(atomic_int *maximum, int value) {
    int old = atomic_load(maximum);
    while (old < value && !atomic_compare_exchange_weak(maximum, &old, value)) {}
}

static void *job(void *opaque) {
    int index = (int)(long)opaque;
    char path[64];
    assert(garlic_mount_path(path, sizeof(path), index) == 0);
    int active, waiting;
    assert(garlic_gate_enter(&admission, admission_limit, NULL, NULL, &active, &waiting) == 0);
    peak(&peak_pipeline, active);
    usleep(1000);
    assert(garlic_gate_enter(&native, native_limit, NULL, NULL, &active, &waiting) == 0);
    peak(&peak_native, active);
    usleep(1000);
    garlic_gate_leave(&native, NULL, NULL);
    garlic_gate_leave(&admission, NULL, NULL);
    atomic_fetch_add(&completed, 1);
    return NULL;
}

static int cancel_wait(void *context, int active, int waiting) {
    (void)context; (void)active; (void)waiting;
    return -1;
}

static void run_batch(void) {
    pthread_t jobs[32];
    for (int i = 0; i < 32; i++)
        assert(pthread_create(&jobs[i], NULL, job, (void *)(long)i) == 0);
    for (int i = 0; i < 32; i++) pthread_join(jobs[i], NULL);
    assert(atomic_load(&completed) == 32);
    assert(atomic_load(&peak_pipeline) <= admission_limit);
    assert(atomic_load(&peak_native) <= native_limit);
    assert(admission.active == 0 && admission.waiting == 0);
    assert(native.active == 0 && native.waiting == 0);
}

static void *abandon(void *unused) {
    (void)unused;
    assert(garlic_gate_enter(&admission, 1, cancel_wait, NULL, NULL, NULL) < 0);
    return NULL;
}

static void *deferred_shutdown(void *unused) {
    (void)unused;
    int old_state;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &old_state);
    assert(garlic_gate_enter(&admission, 1, NULL, NULL, NULL, NULL) == 0);
    atomic_store(&shutdown_ready, 1);
    usleep(10000);
    garlic_gate_leave(&admission, NULL, NULL);
    pthread_setcancelstate(old_state, NULL);
    pthread_testcancel();
    return NULL;
}

int main(void) {
    run_batch();
    admission_limit = 4;
    native_limit = 4;
    atomic_store(&completed, 0);
    atomic_store(&peak_pipeline, 0);
    atomic_store(&peak_native, 0);
    run_batch();
    int active, waiting;
    assert(garlic_gate_enter(&admission, 1, NULL, NULL, &active, &waiting) == 0);
    pthread_t cancelled;
    /* Admission failure while a permit is held must leave no waiter behind. */
    assert(pthread_create(&cancelled, NULL, abandon, NULL) == 0);
    pthread_join(cancelled, NULL);
    assert(admission.active == 1 && admission.waiting == 0);
    garlic_gate_leave(&admission, NULL, NULL);
    assert(admission.active == 0);
    pthread_t shutdown_job;
    assert(pthread_create(&shutdown_job, NULL, deferred_shutdown, NULL) == 0);
    while (!atomic_load(&shutdown_ready)) usleep(100);
    assert(pthread_cancel(shutdown_job) == 0);
    void *shutdown_result = NULL;
    pthread_join(shutdown_job, &shutdown_result);
    assert(shutdown_result == PTHREAD_CANCELED);
    assert(admission.active == 0 && admission.waiting == 0);
    puts("encryption gate tests passed");
    return 0;
}
