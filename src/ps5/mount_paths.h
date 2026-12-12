#ifndef GARLIC_MOUNT_PATHS_H
#define GARLIC_MOUNT_PATHS_H

#include <stddef.h>
#include <stdio.h>

#define GARLIC_MOUNT_PARENT "/data/garlic-mounts"
#define GARLIC_MOUNT_SLOTS 8

/* Worker slots are zero-based; native mount names start at mnt1. */
static inline int garlic_mount_path(char *out, size_t size, int worker_index) {
    if (!out || !size || worker_index < 0 || worker_index >= GARLIC_MOUNT_SLOTS)
        return -1;
    int n = snprintf(out, size, GARLIC_MOUNT_PARENT "/mnt%d", worker_index + 1);
    return n > 0 && (size_t)n < size ? 0 : -1;
}

#endif
