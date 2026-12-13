#ifndef UPLOAD_BACKOFF_H
#define UPLOAD_BACKOFF_H

/* Shared HTTP polling cooldown after an upload endpoint returns 5xx.
 * One failure burst counts as one step; delay is capped at ten minutes. */
static inline unsigned int upload_backoff_seconds(unsigned int failures) {
    if (failures == 0) return 0;
    if (failures > 5) return 600;
    unsigned int delay = 30U << (failures - 1);
    return delay < 600 ? delay : 600;
}

/* A burst of concurrent failures advances the counter only once. */
static inline unsigned int upload_backoff_next(unsigned int failures,
                                                unsigned int remaining) {
    return remaining ? failures : failures + (failures < 6);
}

#endif
