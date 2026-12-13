#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>

#include "config.h"
#include "log.h"
#include "worker_limits.h"

#ifndef WORKER_KEY
#define WORKER_KEY "changeme"
#endif

static int parse_limit(const char *key, const char *value, int minimum,
                       int maximum, int fallback, int *accepted) {
    if (accepted) *accepted = 0;
    char *end = NULL;
    errno = 0;
    long parsed = strtol(value, &end, 10);
    while (end && (*end == ' ' || *end == '\t')) end++;
    if (errno == ERANGE || end == value || (end && *end) ||
        parsed < INT_MIN || parsed > INT_MAX) {
        garlic_log("[Garlic] Invalid %s value; keeping %d\n", key, fallback);
        return fallback;
    }
    if (parsed < minimum || parsed > maximum) {
        int clamped = parsed < minimum ? minimum : maximum;
        garlic_log("[Garlic] %s out of range (%d-%d); using %d\n",
                   key, minimum, maximum, clamped);
        if (accepted) *accepted = 1;
        return clamped;
    }
    if (accepted) *accepted = 1;
    return (int)parsed;
}

static int config_create_default(const char *path, worker_config_t *cfg) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        garlic_log("[Garlic] Failed to create config at %s\n", path);
        return -1;
    }

    char buf[512];
    int n = snprintf(buf, sizeof(buf),
        "serverHost=%s\n"
        "serverPort=%d\n"
        "workerKey=%s\n"
        "pollInterval=%d\n"
        "# Advanced worker limits are optional; see README.md\n",
        cfg->server_host, cfg->server_port, cfg->worker_key, cfg->poll_interval);
    write(fd, buf, n);
    close(fd);

    garlic_log("[Garlic] Created default config at %s\n", path);
    return 0;
}

int config_load(const char *path, worker_config_t *cfg) {
    /* Defaults */
    snprintf(cfg->server_host, sizeof(cfg->server_host), "garlicsaves.com");
    cfg->server_port = 80;
    snprintf(cfg->worker_key, sizeof(cfg->worker_key), "%s", WORKER_KEY);
    cfg->poll_interval = 60;
    cfg->connection_mode = 0;  /* http */
    cfg->tcp_port = 42069;
    snprintf(cfg->work_dir, sizeof(cfg->work_dir), "/data/garlic/work");
    cfg->kill_port = 8088;
    cfg->concurrent_workers = 16;
    cfg->http_workers = 16;
    cfg->encrypt_workers = 16;
    cfg->encrypt_admission_workers = 2;
    cfg->native_encrypt_workers = 2;
    cfg->save_workers = 16;
    cfg->save_workers_explicit = 0;

    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        garlic_log("[Garlic] Config not found at %s, creating default...\n", path);
        return config_create_default(path, cfg);
    }

    char buf[4096];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) return -1;
    buf[n] = 0;

    char *line = buf;
    while (line && *line) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;

        /* Skip comments and blank lines */
        if (line[0] == '#' || line[0] == ';' || line[0] == 0) {
            line = nl ? nl + 1 : NULL;
            continue;
        }

        char *eq = strchr(line, '=');
        if (eq) {
            *eq = 0;
            char *key = line;
            char *val = eq + 1;
            /* Trim leading spaces from value */
            while (*val == ' ' || *val == '\t') val++;
            /* Trim trailing \r */
            char *cr = strchr(val, '\r');
            if (cr) *cr = 0;

            if (strcmp(key, "serverHost") == 0)
                snprintf(cfg->server_host, sizeof(cfg->server_host), "%s", val);
            else if (strcmp(key, "serverPort") == 0)
                cfg->server_port = atoi(val);
            else if (strcmp(key, "workerKey") == 0)
                snprintf(cfg->worker_key, sizeof(cfg->worker_key), "%s", val);
            else if (strcmp(key, "pollInterval") == 0)
                cfg->poll_interval = atoi(val);
            else if (strcmp(key, "connectionMode") == 0) {
                if (strcmp(val, "tcp") == 0 || strcmp(val, "1") == 0)
                    cfg->connection_mode = 1;
                else
                    cfg->connection_mode = 0;
            }
            else if (strcmp(key, "tcpPort") == 0)
                cfg->tcp_port = atoi(val);
            else if (strcmp(key, "workDir") == 0)
                snprintf(cfg->work_dir, sizeof(cfg->work_dir), "%s", val);
            else if (strcmp(key, "killPort") == 0)
                cfg->kill_port = atoi(val);
            else if (strcmp(key, "concurrentWorkers") == 0) {
                int accepted = 0;
                cfg->concurrent_workers = parse_limit(key, val, 1, MAX_WORKERS,
                                                       cfg->concurrent_workers, &accepted);
                if (accepted) cfg->http_workers = cfg->concurrent_workers;
            }
            else if (strcmp(key, "httpConcurrentWorkers") == 0) {
                cfg->http_workers = parse_limit(key, val, 1, MAX_WORKERS,
                                                 cfg->http_workers, NULL);
            }
            else if (strcmp(key, "encryptConcurrentWorkers") == 0)
                cfg->encrypt_workers = parse_limit(key, val, 1, MAX_WORKERS,
                                                    cfg->encrypt_workers, NULL);
            else if (strcmp(key, "encryptAdmissionWorkers") == 0)
                cfg->encrypt_admission_workers = parse_limit(key, val, 1, 4,
                                                              cfg->encrypt_admission_workers, NULL);
            else if (strcmp(key, "nativeEncryptConcurrentWorkers") == 0)
                cfg->native_encrypt_workers = parse_limit(key, val, 1, 4,
                                                           cfg->native_encrypt_workers, NULL);
            else if (strcmp(key, "saveWorkers") == 0) {
                int accepted = 0;
                int requested = parse_limit(key, val, 0, MAX_WORKERS,
                                            cfg->save_workers, &accepted);
                if (accepted) {
                    cfg->save_workers = requested;
                    cfg->save_workers_explicit = 1;
                }
            }
        }
        line = nl ? nl + 1 : NULL;
    }

    if (cfg->save_workers_explicit && cfg->save_workers > cfg->concurrent_workers)
        garlic_log("[Garlic] saveWorkers exceeds concurrentWorkers; using %d\n",
                   cfg->concurrent_workers);
    cfg->save_workers = clamp_workers(cfg->save_workers, 0, cfg->concurrent_workers);

    garlic_log("[Garlic] Config: host=%s port=%d key=%s poll=%ds TCP=%d save=%d%s HTTP=%d\n",
           cfg->server_host, cfg->server_port,
           cfg->worker_key[0] ? "(set)" : "(empty)",
           cfg->poll_interval, cfg->concurrent_workers, cfg->save_workers,
           cfg->save_workers_explicit ? " (local)" : " (server-directed)", cfg->http_workers);
    garlic_log("[Garlic] Encryption concurrency limit=%d\n", cfg->encrypt_workers);
    garlic_log("[Garlic] Encryption admission limit=%d\n", cfg->encrypt_admission_workers);
    garlic_log("[Garlic] Native encryption concurrency limit=%d\n", cfg->native_encrypt_workers);
    return 0;
}
