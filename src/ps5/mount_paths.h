#ifndef MOUNT_PATHS_H
#define MOUNT_PATHS_H

#include <stdio.h>
#include <string.h>
#include "worker_limits.h"

#define GARLIC_MOUNT_PARENT "/data/garlic-mounts"

static inline int garlic_mount_path(char *out, size_t size, int index) {
    if (index < 0 || index >= MAX_WORKERS) return -1;
    int n = snprintf(out, size, GARLIC_MOUNT_PARENT "/mnt%d", index + 1);
    return n > 0 && (size_t)n < size ? 0 : -1;
}

/* Startup cleanup visits only names used by this worker, including old releases. */
static inline int garlic_stale_mount_path(char *out, size_t size, int slot) {
    if (slot < 0 || slot >= MAX_WORKERS + 9) return -1;
    if (slot == 0) {
        int n = snprintf(out, size, "/data/garlic_mnt");
        return n > 0 && (size_t)n < size ? 0 : -1;
    }
    if (slot <= 8) {
        int n = snprintf(out, size, "/data/garlic_mnt_w%d", slot - 1);
        return n > 0 && (size_t)n < size ? 0 : -1;
    }
    return garlic_mount_path(out, size, slot - 9);
}

static inline int garlic_staging_path(char *out, size_t size, int index,
                                      int sample, const char *name) {
    if (index < 0 || index >= MAX_WORKERS || !name || !*name ||
        strchr(name, '/')) return -1;
    int n = snprintf(out, size, "/data/save_files/_%s_%d_%s",
                     sample ? "sample" : "work", index, name);
    return n > 0 && (size_t)n < size ? 0 : -1;
}

#endif
