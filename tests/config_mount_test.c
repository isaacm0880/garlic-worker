#include <assert.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "config.h"
#include "worker_limits.h"
#include "mount_paths.h"

void garlic_log(const char *fmt, ...) { (void)fmt; }

static worker_config_t load_text(const char *text) {
    char path[] = "/tmp/garlic-config-test-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    assert(write(fd, text, strlen(text)) == (ssize_t)strlen(text));
    close(fd);
    worker_config_t cfg;
    assert(config_load(path, &cfg) == 0);
    unlink(path);
    return cfg;
}

int main(void) {
    char generated[] = "/tmp/garlic-generated-test-XXXXXX";
    int generated_fd = mkstemp(generated);
    assert(generated_fd >= 0);
    close(generated_fd);
    unlink(generated);
    worker_config_t created;
    assert(config_load(generated, &created) == 0);
    assert(created.http_workers == 1 && !created.save_workers_explicit);
    generated_fd = open(generated, O_RDONLY);
    assert(generated_fd >= 0);
    char generated_text[1024] = {0};
    assert(read(generated_fd, generated_text, sizeof(generated_text) - 1) > 0);
    close(generated_fd);
    unlink(generated);
    assert(strstr(generated_text, "# saveWorkers=4") != NULL);

    worker_config_t cfg = load_text("serverHost=example.com\n");
    assert(cfg.concurrent_workers == 4 && cfg.http_workers == 1);
    assert(cfg.save_workers == 4 && !cfg.save_workers_explicit);
    assert(select_save_workers(4, cfg.save_workers, 0, 2, 1) == 2);
    assert(select_save_workers(4, cfg.save_workers, 0, 0, 0) == 4);

    cfg = load_text("concurrentWorkers=40\nhttpConcurrentWorkers=40\nsaveWorkers=40\n");
    assert(cfg.concurrent_workers == 32 && cfg.http_workers == 32);
    assert(cfg.save_workers == 32 && cfg.save_workers_explicit);
    assert(select_save_workers(32, cfg.save_workers, 1, 0, 1) == 32);

    cfg = load_text("saveWorkers=0\nconcurrentWorkers=12\n");
    assert(cfg.save_workers == 0 && cfg.concurrent_workers == 12);
    assert(select_save_workers(12, 0, 1, 8, 1) == 0);
    assert(select_save_workers(12, 4, 0, 99, 1) == 12);
    assert(select_save_workers(12, 4, 0, -2, 1) == 0);

    cfg = load_text("concurrentWorkers=2\n");
    assert(cfg.http_workers == 2 && cfg.save_workers == 2);
    cfg = load_text("concurrentWorkers=0\nhttpConcurrentWorkers=0\n");
    assert(cfg.concurrent_workers == 1 && cfg.http_workers == 1);

    char path[64];
    assert(garlic_mount_path(path, sizeof(path), 0) == 0);
    assert(strcmp(path, "/data/garlic-mounts/mnt1") == 0);
    assert(garlic_mount_path(path, sizeof(path), 31) == 0);
    assert(strcmp(path, "/data/garlic-mounts/mnt32") == 0);
    assert(garlic_mount_path(path, sizeof(path), 32) < 0);
    assert(garlic_mount_path(path, 4, 0) < 0);

    /* Startup cleanup only visits names owned by this and older releases. */
    assert(garlic_stale_mount_path(path, sizeof(path), 0) == 0);
    assert(strcmp(path, "/data/garlic_mnt") == 0);
    assert(garlic_stale_mount_path(path, sizeof(path), 8) == 0);
    assert(strcmp(path, "/data/garlic_mnt_w7") == 0);
    assert(garlic_stale_mount_path(path, sizeof(path), 9) == 0);
    assert(strcmp(path, "/data/garlic-mounts/mnt1") == 0);
    assert(garlic_stale_mount_path(path, sizeof(path), 40) == 0);
    assert(strcmp(path, "/data/garlic-mounts/mnt32") == 0);
    assert(garlic_stale_mount_path(path, sizeof(path), 41) < 0);
    char other[64];
    assert(garlic_staging_path(path, sizeof(path), 0, 0, "same.sav") == 0);
    assert(garlic_staging_path(other, sizeof(other), 1, 0, "same.sav") == 0);
    assert(strcmp(path, other) != 0);
    assert(garlic_staging_path(other, sizeof(other), 0, 1, "same.sav") == 0);
    assert(strcmp(path, other) != 0);
    assert(garlic_staging_path(other, sizeof(other), 0, 0, "../user.sav") < 0);
    puts("config and mount allocation tests passed");
    return 0;
}
