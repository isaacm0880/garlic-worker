#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include "zip.h"
void garlic_log(const char *fmt, ...) { (void)fmt; }
static int rename_calls;
int __wrap_rename(const char *old_path, const char *new_path) {
    (void)old_path; (void)new_path;
    rename_calls++;
    errno = EBUSY;
    return -1;
}
int main(int argc, char **argv) {
    assert(argc == 4);
    char dest[] = "/tmp/garlic-zip-test-XXXXXX";
    assert(mkdtemp(dest));
    pid_t child = fork();
    assert(child >= 0);
    if (child == 0) {
        struct rlimit limit = {4, 4};
        assert(setrlimit(RLIMIT_NOFILE, &limit) == 0);
        int rc = zip_extract_file(argv[1], dest);
        _exit(rc < 0 ? 0 : 1);
    }
    int status;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    assert(zip_extract_file(argv[1], dest) == 1);
    char path[256];
    snprintf(path, sizeof(path), "%s/file.txt", dest);
    FILE *file = fopen(path, "r");
    assert(file);
    char buf[16] = {0};
    assert(fread(buf, 1, 4, file) == 4);
    assert(strcmp(buf, "test") == 0);
    fclose(file);
    unlink(path);
    rmdir(dest);
    char rooted[] = "/tmp/garlic-root-test-XXXXXX";
    assert(mkdtemp(rooted));
    char save_name[64] = "SAVE";
    assert(zip_extract_single_save(argv[2], rooted, save_name, sizeof(save_name)) == 4);
    assert(rename_calls == 0);
    assert(strcmp(save_name, "SAVE") == 0);
    snprintf(path, sizeof(path), "%s/sce_sys/param.sfo", rooted);
    assert(access(path, F_OK) == 0);
    snprintf(path, sizeof(path), "%s/chives.json", rooted);
    assert(access(path, F_OK) == 0);
    snprintf(path, sizeof(path), "%s/PS5PARAM", rooted);
    assert(access(path, F_OK) == 0);
    snprintf(path, sizeof(path), "%s/sdimg_SAVE", rooted);
    assert(access(path, F_OK) != 0);
    char wrong_name[64] = "WRONG";
    assert(zip_extract_single_save(argv[2], rooted, wrong_name, sizeof(wrong_name)) == -2);
    char multi[] = "/tmp/garlic-multi-test-XXXXXX";
    assert(mkdtemp(multi));
    assert(zip_extract_file(argv[3], multi) == 2);
    snprintf(path, sizeof(path), "%s/SAVE_A/sce_sys/param.sfo", multi);
    assert(access(path, F_OK) == 0);
    snprintf(path, sizeof(path), "%s/SAVE_B/sce_sys/param.sfo", multi);
    assert(access(path, F_OK) == 0);
    puts("ZIP extract I/O and layout tests passed");
}
