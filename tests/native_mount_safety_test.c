#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "mount_paths.h"
#include "native_mount_safety.h"

static _Atomic int slots[MAX_WORKERS];

typedef struct { int index; int result; int mine; int mount_ok; } reservation_t;
static void *reserve_thread(void *opaque) {
    reservation_t *one = opaque;
    one->mine = -1;
    one->result = garlic_reserve_slot(slots, MAX_WORKERS, one->index, &one->mine);
    if (one->result == 0) {
        garlic_mount_owner_t owner = {0, -1, -1, 0, 0};
        one->mount_ok = garlic_mount_claim(&owner, one->index, getpid(), one->index + 1) == 0 &&
            garlic_mount_can_unmount(&owner, one->index, getpid());
        garlic_mount_released(&owner);
        one->mount_ok &= !owner.mounted;
    }
    return NULL;
}

static int simulated_unmount(garlic_mount_owner_t *owner, int index,
                             pid_t pid, int kernel_result) {
    if (!garlic_mount_can_unmount(owner, index, pid)) return -1;
    if (kernel_result < 0) { owner->blocked = 1; return -1; }
    garlic_mount_released(owner);
    return 0;
}

int main(void) {
    const char *existing[] = { "/data/garlic-mounts/mnt4", "/data/garlic_mnt_w2" };
    assert(garlic_mount_destination_occupied("/data/garlic-mounts/mnt4", existing, 2));
    assert(!garlic_mount_destination_occupied("/data/garlic-mounts/mnt1", existing, 2));
    assert(garlic_mount_destination_occupied("/data/garlic_mnt_w2", existing, 2));
    /* A stale mount still blocks a restarted worker; directory contents are irrelevant. */
    assert(garlic_mount_destination_occupied("/data/garlic-mounts/mnt4", existing, 2));
    assert(garlic_mount_destination_occupied("/data/garlic-mounts/mnt1", NULL, 0));
    assert(garlic_mount_table_status("/data/garlic-mounts/mnt4", 1,
               "/data/garlic-mounts/mnt4", "/data") == 1);
    assert(garlic_mount_table_status("/data/garlic-mounts/mnt4", 0,
               "/data", "/data") == 0);
    assert(garlic_mount_table_status("/data/garlic-mounts/mnt4", 1,
               "/data", "/data") < 0);
    assert(garlic_mount_table_status("/data/garlic-mounts/mnt4", 0,
               "/other", "/data") < 0);

    garlic_mount_owner_t owner = {0, -1, -1, 0, 0};
    assert(!garlic_mount_can_unmount(&owner, 3, getpid()));
    assert(garlic_mount_claim(&owner, 3, getpid(), 77) == 0);
    assert(garlic_mount_can_unmount(&owner, 3, getpid()));
    assert(!garlic_mount_can_unmount(&owner, 2, getpid()));
    assert(!garlic_mount_can_unmount(&owner, 3, getpid() + 1));
    assert(simulated_unmount(&owner, 3, getpid(), -1) < 0);
    assert(!garlic_mount_can_unmount(&owner, 3, getpid()));
    /* Failed cleanup keeps ownership recorded and blocks another job or mount. */
    assert(owner.mounted && owner.handle == 77 && owner.blocked);
    assert(garlic_mount_claim(&owner, 3, getpid(), 79) < 0);
    garlic_mount_owner_t duplicate_mount = {0, -1, -1, 0, 0};
    assert(garlic_mount_claim(&duplicate_mount, 3, getpid(), 78) == 0);
    assert(garlic_mount_claim(&duplicate_mount, 3, getpid(), 79) < 0);
    assert(duplicate_mount.blocked);
    garlic_mount_owner_t clean = {0, -1, -1, 0, 0};
    assert(garlic_mount_claim(&clean, 4, getpid(), 88) == 0);
    assert(simulated_unmount(&clean, 4, getpid(), 0) == 0);
    assert(!clean.mounted && !garlic_mount_can_unmount(&clean, 4, getpid()));
    garlic_mount_owner_t ambiguous = {0, -1, -1, 0, 0};
    assert(garlic_mount_claim(&ambiguous, 0, getpid(), 0) < 0 && ambiguous.blocked);

    reservation_t reservations[MAX_WORKERS];
    pthread_t threads[MAX_WORKERS];
    for (int i = 0; i < MAX_WORKERS; ++i) {
        reservations[i].index = i;
        assert(pthread_create(&threads[i], NULL, reserve_thread, &reservations[i]) == 0);
    }
    for (int i = 0; i < MAX_WORKERS; ++i) {
        assert(pthread_join(threads[i], NULL) == 0);
        assert(reservations[i].result == 0 && reservations[i].mine == i &&
               reservations[i].mount_ok);
    }
    reservation_t duplicate = { .index = 4 };
    reserve_thread(&duplicate);
    assert(duplicate.result < 0);

    char dir[] = "/tmp/garlic-native-lock-XXXXXX";
    assert(mkdtemp(dir));
    assert(garlic_startup_lock(dir) < 0);
    char path[256], link[256];
    snprintf(path, sizeof(path), "%s/worker.lock", dir);
    snprintf(link, sizeof(link), "%s/link.lock", dir);
    int fd = garlic_startup_lock(path);
    assert(fd >= 0 && garlic_startup_lock_valid(fd, path));
    pid_t child = fork();
    assert(child >= 0);
    if (child == 0) _exit(garlic_startup_lock(path) < 0 ? 0 : 1);
    int status;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    assert(symlink(path, link) == 0 && garlic_startup_lock(link) < 0);
    assert(unlink(link) == 0);
    assert(unlink(path) == 0);
    assert(!garlic_startup_lock_valid(fd, path));
    close(fd);
    assert(rmdir(dir) == 0);
    puts("PASS: native mount ownership, stale slots, locking, and 32 reservations");
    return 0;
}
