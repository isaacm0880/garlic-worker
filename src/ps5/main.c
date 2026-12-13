/*
 * Garlic Worker - PS5 save processing worker for Garlic Saves
 * Polls HTOS-web server for jobs (decrypt, encrypt, resign, reregion)
 * and processes them using PS5 PFS operations.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <stdarg.h>
#include <errno.h>
#include <fcntl.h>

#include "config.h"
#include "worker.h"
#include "savedata.h"
#include "zip.h"
#include "util.h"

/* ── SDK imports ───────────────────────────────────────────────── */
int sceUserServiceInitialize(void *);

typedef struct { char unused[45]; char message[3075]; } notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);

#include <ps5/kernel.h>
#include "log.h"
#include "killswitch.h"
#include "native_mount_safety.h"

/* ── Notification ──────────────────────────────────────────────── */
static void notify(const char *fmt, ...) {
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    va_list a;
    va_start(a, fmt);
    vsnprintf(req.message, sizeof(req.message), fmt, a);
    va_end(a);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
    garlic_log("[Garlic] %s\n", req.message);
}

/* ── Main ──────────────────────────────────────────────────────── */
int main(void) {
    /* Name this payload */
    syscall(SYS_thr_set_name, -1, "garlic-worker.elf");

    /* Initialize PS5 services */
    sceUserServiceInitialize(0);
    kernel_set_ucred_authid(getpid(), 0x4800000000000010ULL);
    signal(SIGPIPE, SIG_IGN);

    /* Acquire the lock before scanning mount names or touching shared work
     * paths. The descriptor stays open for the life of the payload. */
    if (mkdir("/data/garlic", 0777) < 0 && errno != EEXIST) {
        notify("Garlic Worker startup stopped: data directory unavailable");
        return 1;
    }
    struct stat data_st;
    if (lstat("/data/garlic", &data_st) < 0 || !S_ISDIR(data_st.st_mode)) {
        notify("Garlic Worker startup stopped: unsafe data directory");
        return 1;
    }
    int lock_fd = garlic_startup_lock("/data/garlic/worker.lock");
    if (lock_fd < 0) {
        printf("[Garlic] Startup lock open failed (errno=%d, pid=%d)\n", errno, getpid());
        notify("Garlic Worker startup stopped: lock file unavailable");
        return 1;
    }
    if (save_native_set_lock(lock_fd) < 0) {
        close(lock_fd);
        notify("Garlic Worker startup stopped: lock validation failed");
        return 1;
    }

    mkdir("/data/garlic/work", 0777);
    mkdir("/data/save_files", 0777);
    log_init();
    if (save_native_preflight() < 0) {
        garlic_log("[Garlic] Native mount preflight failed; no worker started\n");
        notify("Garlic Worker startup stopped: occupied or unverifiable native mount");
        return 1;
    }
    savedata_init();
    zip_init_crc();

    /* Load config */
    worker_config_t cfg;
    if (config_load("/data/garlic/config.ini", &cfg) < 0) {
        garlic_log("[Garlic] Config load failed; no worker started\n");
        return 1;
    }

    garlic_log("[Garlic] Build: %s experimental/configurable-workers-mounts+native-gate-2 pid=%d\n",
               WORKER_VERSION, getpid());
    garlic_log("[Garlic] Startup: mode=%s HTTP=%d TCP=%d save=%d (%s) poll=%ds\n",
               cfg.connection_mode ? "TCP" : "HTTP", cfg.http_workers,
               cfg.concurrent_workers, cfg.save_workers,
               cfg.save_workers_explicit ? "local" : "server-directed", cfg.poll_interval);
    int effective_admission = cfg.encrypt_workers < cfg.encrypt_admission_workers
        ? cfg.encrypt_workers : cfg.encrypt_admission_workers;
    int effective_native = cfg.native_encrypt_workers < effective_admission
        ? cfg.native_encrypt_workers : effective_admission;
    garlic_log("[Garlic] Encryption limits: jobs=%d admission=%d native=%d effective_pipeline=%d effective_native=%d\n",
               cfg.encrypt_workers, cfg.encrypt_admission_workers,
               cfg.native_encrypt_workers, effective_admission, effective_native);
    garlic_log("[Garlic] Mounts: /data/garlic-mounts/mnt1..mnt32; occupied slots block startup\n");

    /* Start kill switch listener */
    killswitch_start(cfg.kill_port);

    /* Start worker loop (never returns) */
    if (cfg.connection_mode == 1) {
        notify("Garlic Worker started (TCP %s:%d, workers=%d, save=%s)",
               cfg.server_host, cfg.tcp_port, cfg.concurrent_workers,
               cfg.save_workers_explicit ? "local" : "server/default");
        log_stream_start(9089);
        worker_loop_tcp(&cfg);
    } else {
        notify("Garlic Worker started (%s:%d, HTTP x%d)", cfg.server_host, cfg.server_port, cfg.http_workers);
        log_stream_start(9089);
        worker_loop(&cfg);
    }

    return 0;
}
