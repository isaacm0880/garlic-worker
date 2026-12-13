#ifndef CONFIG_H
#define CONFIG_H

typedef struct {
    char server_host[256];
    int  server_port;
    char worker_key[256];
    int  poll_interval;
    int  connection_mode;  /* 0=http (default), 1=tcp */
    int  tcp_port;         /* default 9090 */
    char work_dir[256];
    int  kill_port;
    int  concurrent_workers;
    int  http_workers;
    int  encrypt_workers; /* concurrent encrypt/createsave jobs, default 16 */
    int  encrypt_admission_workers; /* expensive encryption pipelines, default 2 */
    int  native_encrypt_workers; /* concurrent PS5 native encryption sections, default 2 */
    int  save_workers;
    int  save_workers_explicit;
} worker_config_t;

int config_load(const char *path, worker_config_t *cfg);

#endif
