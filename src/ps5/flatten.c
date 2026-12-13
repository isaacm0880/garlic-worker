#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "chives.h"
#include "json.h"
#include "log.h"
#include "util.h"
#include "flatten.h"
#include "fd_usage.h"

static int flatten_failed(const char *job_id, int worker_id, const char *stage, int error) {
    garlic_log("[Garlic] Flatten failed worker=%d job=%s stage=%s errno=%d open_fds_0_255=%d fd_limit=%ld\n",
               worker_id, job_id, stage, error, garlic_open_fd_count(),
               sysconf(_SC_OPEN_MAX));
    return -1;
}
static int join_path(char *out, size_t size, const char *parent, const char *child) {
    int n = snprintf(out, size, "%s/%s", parent, child);
    return n >= 0 && (size_t)n < size ? 0 : -1;
}

static int is_ps5_sidecar(const char *name) {
    return strcmp(name, "PS5PARAM") == 0 || strcmp(name, "PS5PARAM_SIZE") == 0 ||
           strcmp(name, "PS5KEY") == 0 || strcmp(name, "PS5IMAGE") == 0 ||
           strcmp(name, "chives.json") == 0;
}

int flatten_single_save_directory(const char *files_dir, char *save_name, size_t save_name_size, const char *job_id, int worker_id) {
    char root_sfo[MAX_PATH_LEN];
    if (join_path(root_sfo, sizeof(root_sfo), files_dir, "sce_sys/param.sfo") < 0)
        return flatten_failed(job_id, worker_id, "root_path_long", ENAMETOOLONG);
    struct stat root_st;

    char preferred[MAX_PATH_LEN] = {0};
    if (save_name && save_name[0]) snprintf(preferred, sizeof(preferred), "%s", save_name);
    char chives_path[MAX_PATH_LEN], chives_json[CHIVES_MAX_JSON + 1] = {0};
    if (join_path(chives_path, sizeof(chives_path), files_dir, "chives.json") < 0)
        return flatten_failed(job_id, worker_id, "chives_path_long", ENAMETOOLONG);
    int chives_fd = open(chives_path, O_RDONLY);
    if (chives_fd >= 0) {
        ssize_t chives_size = read(chives_fd, chives_json, CHIVES_MAX_JSON);
        close(chives_fd);
        if (chives_size > 0 && !preferred[0])
            json_get_string(chives_json, "save_directory", preferred, sizeof(preferred));
    }
    for (;;) {
        if (stat(root_sfo, &root_st) == 0 && S_ISREG(root_st.st_mode)) return 0;
        DIR *root = opendir(files_dir);
        if (!root) return flatten_failed(job_id, worker_id, "open_root", errno);
        char only[MAX_PATH_LEN] = {0};
        int entries = 0;
        struct dirent *ent;
        while ((ent = readdir(root))) {
            if (ent->d_name[0] == '.' || is_ps5_sidecar(ent->d_name)) continue;
            if (preferred[0] && strcmp(ent->d_name, preferred) != 0) continue;
            entries++;
            snprintf(only, sizeof(only), "%s", ent->d_name);
        }
        closedir(root);
        if (preferred[0] && !entries) {
            if (strncmp(preferred, "sdimg_", 6) == 0)
                return flatten_failed(job_id, worker_id, "preferred_missing", ENOENT);
            char with_prefix[MAX_PATH_LEN];
            if (strlen(preferred) > sizeof(with_prefix) - 7)
                return flatten_failed(job_id, worker_id, "preferred_path_long", ENAMETOOLONG);
            memcpy(with_prefix, "sdimg_", 6);
            memcpy(with_prefix + 6, preferred, strlen(preferred) + 1);
            snprintf(preferred, sizeof(preferred), "%s", with_prefix);
            continue;
        }
        if (entries != 1) return 0;

        char nested[MAX_PATH_LEN],staging[MAX_PATH_LEN];
        if (join_path(nested, sizeof(nested), files_dir, only) < 0 ||
            snprintf(staging, sizeof(staging), "%s.flatten", files_dir) >= (int)sizeof(staging))
            return flatten_failed(job_id, worker_id, "staging_path_long", ENAMETOOLONG);
        struct stat st;
        if (stat(nested, &st) < 0 || !S_ISDIR(st.st_mode)) return 0;
        if (save_name && save_name_size && !save_name[0])
            snprintf(save_name, save_name_size, "%s", only);
        if (rmdir(staging) < 0 && errno != ENOENT)
            return flatten_failed(job_id, worker_id, "staging_busy", errno);
        if (rename(nested, staging) < 0)
            return flatten_failed(job_id, worker_id, "rename_enclosing", errno);

        DIR *sub = opendir(staging);
        if (!sub) return flatten_failed(job_id, worker_id, "open_staging", errno);
        while ((ent = readdir(sub))) {
            if (!strcmp(ent->d_name, ".") || !strcmp(ent->d_name, "..")) continue;
            char src[MAX_PATH_LEN], dst[MAX_PATH_LEN];
            if (join_path(src, sizeof(src), staging, ent->d_name) < 0 ||
                join_path(dst, sizeof(dst), files_dir, ent->d_name) < 0) {
                closedir(sub);
                return flatten_failed(job_id, worker_id, "child_path_long", ENAMETOOLONG);
            }
            if (rename(src, dst) < 0) {
                int rename_errno = errno;
                closedir(sub);
                return flatten_failed(job_id, worker_id, "move_child", rename_errno);
            }
        }
        closedir(sub);
        if (rmdir(staging) < 0)
            return flatten_failed(job_id, worker_id, "remove_staging", errno);
        preferred[0] = '\0';
    }
}
