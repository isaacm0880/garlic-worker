#ifndef GARLIC_NATIVE_MOUNT_SAFETY_H
#define GARLIC_NATIVE_MOUNT_SAFETY_H

#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

typedef struct {
    int mounted;
    int handle;
    int worker_index;
    pid_t pid;
    int blocked;
} garlic_mount_owner_t;

static inline int garlic_reserve_slot(_Atomic int *slots, int count, int index, int *mine) {
    if (!slots || !mine || index < 0 || index >= count) return -1;
    if (*mine == index) return 0;
    if (*mine != -1) return -1;
    int free_slot = 0;
    if (!atomic_compare_exchange_strong(&slots[index], &free_slot, 1)) return -1;
    *mine = index;
    return 0;
}

static inline int garlic_mount_destination_occupied(const char *path,
                                                     const char *const *mounts, int count) {
    if (!path || !mounts || count < 0) return 1;
    for (int i = 0; i < count; ++i)
        if (mounts[i] && strcmp(path, mounts[i]) == 0) return 1;
    return 0;
}

/* 0=free, 1=mounted here, -1=contradictory or unavailable evidence. */
static inline int garlic_mount_table_status(const char *path, int exact_entry,
                                            const char *destination_mount,
                                            const char *parent_mount) {
    if (!path || !destination_mount || !parent_mount) return -1;
    if (exact_entry && strcmp(destination_mount, path) == 0) return 1;
    if (!exact_entry && strcmp(destination_mount, parent_mount) == 0) return 0;
    return -1;
}

static inline int garlic_mount_claim(garlic_mount_owner_t *owner, int worker_index,
                                     pid_t pid, int handle) {
    if (!owner || owner->blocked || owner->mounted || handle <= 0) {
        if (owner) owner->blocked = 1;
        return -1;
    }
    owner->mounted = 1;
    owner->handle = handle;
    owner->worker_index = worker_index;
    owner->pid = pid;
    return 0;
}

static inline int garlic_mount_can_unmount(const garlic_mount_owner_t *owner,
                                            int worker_index, pid_t pid) {
    return owner && !owner->blocked && owner->mounted && owner->handle > 0 &&
           owner->worker_index == worker_index && owner->pid == pid;
}

static inline void garlic_mount_released(garlic_mount_owner_t *owner) {
    owner->mounted = 0;
    owner->handle = -1;
    owner->worker_index = -1;
    owner->pid = 0;
}

/* A lock failure, symlink, replacement, or unsupported lock is fatal to startup. */
static inline int garlic_startup_lock(const char *path) {
    struct stat before, after;
    if (!path) return -1;
    if (lstat(path, &before) == 0) {
        if (!S_ISREG(before.st_mode)) return -1;
    } else if (errno != ENOENT) return -1;
    int fd = open(path, O_CREAT | O_RDWR | O_NOFOLLOW, 0600);
    if (fd < 0) return -1;
    if (fstat(fd, &after) < 0 || !S_ISREG(after.st_mode) || after.st_nlink != 1 ||
        lstat(path, &before) < 0 || before.st_dev != after.st_dev ||
        before.st_ino != after.st_ino) {
        close(fd);
        return -1;
    }
    struct flock lock = {0};
    lock.l_type = F_WRLCK;
    lock.l_whence = SEEK_SET;
    if (fcntl(fd, F_SETLK, &lock) < 0) {
        close(fd);
        return -1;
    }
    if (lstat(path, &before) < 0 || before.st_dev != after.st_dev ||
        before.st_ino != after.st_ino) {
        close(fd);
        return -1;
    }
    return fd;
}

static inline int garlic_startup_lock_valid(int fd, const char *path) {
    struct stat opened, named;
    return fd >= 0 && path && fstat(fd, &opened) == 0 &&
           lstat(path, &named) == 0 && S_ISREG(named.st_mode) &&
           opened.st_nlink == 1 && opened.st_dev == named.st_dev &&
           opened.st_ino == named.st_ino;
}

#endif
