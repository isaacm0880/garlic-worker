#ifndef GARLIC_ENCRYPTION_GATE_H
#define GARLIC_ENCRYPTION_GATE_H

#include <errno.h>
#include <pthread.h>
#include <time.h>

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t changed;
    int active;
    int waiting;
} garlic_gate_t;

#define GARLIC_GATE_INITIALIZER { PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0, 0 }

typedef int (*garlic_gate_wait_fn)(void *context, int active, int waiting);

/* The callback runs without the gate mutex. A negative result abandons the
 * request, so a disconnected TCP worker never consumes an admission slot. */
static inline int garlic_gate_enter(garlic_gate_t *gate, int limit,
                                    garlic_gate_wait_fn on_wait, void *context,
                                    int *active, int *waiting) {
    if (limit < 1) return -1;
    pthread_mutex_lock(&gate->mutex);
    gate->waiting++;
    while (gate->active >= limit) {
        int current_active = gate->active;
        int current_waiting = gate->waiting;
        pthread_mutex_unlock(&gate->mutex);
        if (on_wait && on_wait(context, current_active, current_waiting) < 0) {
            pthread_mutex_lock(&gate->mutex);
            gate->waiting--;
            pthread_mutex_unlock(&gate->mutex);
            return -1;
        }
        pthread_mutex_lock(&gate->mutex);
        if (gate->active < limit) break;
        struct timespec deadline;
        clock_gettime(CLOCK_REALTIME, &deadline);
        deadline.tv_sec += 30;
        (void)pthread_cond_timedwait(&gate->changed, &gate->mutex, &deadline);
    }
    gate->waiting--;
    gate->active++;
    if (active) *active = gate->active;
    if (waiting) *waiting = gate->waiting;
    pthread_mutex_unlock(&gate->mutex);
    return 0;
}

static inline void garlic_gate_leave(garlic_gate_t *gate, int *active, int *waiting) {
    pthread_mutex_lock(&gate->mutex);
    if (gate->active > 0) gate->active--;
    if (active) *active = gate->active;
    if (waiting) *waiting = gate->waiting;
    pthread_cond_signal(&gate->changed);
    pthread_mutex_unlock(&gate->mutex);
}

#endif
