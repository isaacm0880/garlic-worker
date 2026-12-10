#ifndef WORKER_LIMITS_H
#define WORKER_LIMITS_H

#define MAX_WORKERS 32

static inline int clamp_workers(int value, int minimum, int maximum) {
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

static inline int select_save_workers(int total, int local, int explicit_local,
                                      int server, int has_server) {
    int requested = explicit_local || !has_server ? local : server;
    return clamp_workers(requested, 0, clamp_workers(total, 1, MAX_WORKERS));
}

#endif
