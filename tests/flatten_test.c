#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "flatten.h"
static char last_log[256];
void garlic_log(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(last_log, sizeof(last_log), fmt, args);
    va_end(args);
}
static void touch(const char *path) {
    int fd = open(path, O_CREAT | O_WRONLY, 0600);
    assert(fd >= 0);
    close(fd);
}
int main(void) {
    char root[] = "/tmp/garlic-flatten-XXXXXX";
    assert(mkdtemp(root));
    char path[512], name[256] = "sdimg_SAVE";
    snprintf(path, sizeof(path), "%s/sdimg_SAVE", root);
    assert(mkdir(path, 0700) == 0);
    snprintf(path, sizeof(path), "%s/sdimg_SAVE/sce_sys", root);
    assert(mkdir(path, 0700) == 0);
    snprintf(path, sizeof(path), "%s/sdimg_SAVE/sce_sys/param.sfo", root);
    touch(path);
    snprintf(path, sizeof(path), "%s/sdimg_SAVE/.metadata", root);
    touch(path);
    assert(flatten_single_save_directory(root, name, sizeof(name), "test-job", 7) == 0);
    snprintf(path, sizeof(path), "%s/.metadata", root);
    assert(access(path, F_OK) == 0);
    unlink(path);
    snprintf(path, sizeof(path), "%s/sce_sys/param.sfo", root);
    assert(access(path, F_OK) == 0);
    unlink(path);
    snprintf(path, sizeof(path), "%s/sce_sys", root);
    assert(rmdir(path) == 0);
    strcpy(name, "sdimg_MISSING");
    assert(flatten_single_save_directory(root, name, sizeof(name), "test-job", 7) < 0);
    assert(strstr(last_log, "worker=7 job=test-job stage=preferred_missing errno=2"));
    assert(rmdir(root) == 0);
    puts("flatten test passed");
}
