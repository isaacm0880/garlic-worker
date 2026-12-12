#include <assert.h>
#include <string.h>
#include "../src/ps5/mount_paths.h"

int main(void) {
    char path[64], other[64];
    for (int i = 0; i < GARLIC_MOUNT_SLOTS; ++i) {
        assert(garlic_mount_path(path, sizeof(path), i) == 0);
        assert(garlic_mount_path(other, sizeof(other), i) == 0);
        assert(strcmp(path, other) == 0);
        if (i) {
            assert(garlic_mount_path(other, sizeof(other), i - 1) == 0);
            assert(strcmp(path, other) != 0);
        }
    }
    assert(garlic_mount_path(path, sizeof(path), 0) == 0);
    assert(strcmp(path, "/data/garlic-mounts/mnt1") == 0);
    assert(garlic_mount_path(path, sizeof(path), 7) == 0);
    assert(strcmp(path, "/data/garlic-mounts/mnt8") == 0);
    assert(garlic_mount_path(path, sizeof(path), -1) < 0);
    assert(garlic_mount_path(path, sizeof(path), 8) < 0);
    assert(garlic_mount_path(path, 4, 0) < 0);
    assert(garlic_mount_path(NULL, sizeof(path), 0) < 0);
    assert(garlic_mount_path(path, 0, 0) < 0);
    return 0;
}
