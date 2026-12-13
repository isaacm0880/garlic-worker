#ifndef GARLIC_FD_USAGE_H
#define GARLIC_FD_USAGE_H
#include <errno.h>
#include <fcntl.h>
/* A bounded, allocation-free snapshot that still works when opendir fails
 * because the process has exhausted its descriptor limit. */
static inline int garlic_open_fd_count(void) {
    int saved_errno = errno;
    int count = 0;
    for (int fd = 0; fd < 256; fd++)
        if (fcntl(fd, F_GETFD) >= 0) count++;
    errno = saved_errno;
    return count;
}
#endif
