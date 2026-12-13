#define _GNU_SOURCE
#include <assert.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "http.h"
#include "upload_backoff.h"

static char logs[4096];
void garlic_log(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    size_t used = strlen(logs);
    vsnprintf(logs + used, sizeof(logs) - used, fmt, args);
    va_end(args);
}
int sceNetInit(void) { return 0; }
int sceNetPoolCreate(const char *name, int size, int flags) { (void)name; (void)size; (void)flags; return -1; }
int sceNetResolverCreate(const char *name, int pool, int flags) { (void)name; (void)pool; (void)flags; return -1; }
int sceNetResolverStartNtoa(int rid, const char *host, struct in_addr *addr, int timeout, int retries, int flags) {
    (void)rid; (void)host; (void)addr; (void)timeout; (void)retries; (void)flags; return -1;
}
int sceNetResolverDestroy(int rid) { (void)rid; return 0; }
int sceNetPoolDestroy(int pool) { (void)pool; return 0; }

typedef struct { int listener; int fail; int saw_json; } server_t;
static void *serve(void *opaque) {
    server_t *server = opaque;
    int requests = server->fail ? 1 : 3;
    for (int i = 0; i < requests; i++) {
        int fd = accept(server->listener, NULL, NULL);
        assert(fd >= 0);
        char request[8192] = {0};
        size_t size = 0;
        while (!strstr(request, "\r\n\r\n")) {
            assert(size + 1 < sizeof(request));
            assert(recv(fd, request + size, 1, 0) == 1);
            size++;
        }
        char *length = strcasestr(request, "Content-Length:");
        int body_len = length ? atoi(length + 15) : 0;
        assert((size_t)body_len + size < sizeof(request));
        while (body_len > 0) {
            int n = recv(fd, request + size, body_len, 0);
            assert(n > 0);
            size += n;
            body_len -= n;
        }
        request[size] = 0;
        if (i == 1 && strstr(request, "{\"key1\":\"secret\"}")) server->saw_json = 1;
        const char *body = server->fail
            ? "{\"code\":\"internal_error\",\"detail\":\"secret-api-key\"}"
            : i == 0 ? "{\"upload_id\":\"test-id\"}" : "{}";
        char response[512];
        int n = snprintf(response, sizeof(response), "HTTP/1.0 %d Test\r\nContent-Length: %zu\r\n\r\n%s",
                         server->fail ? 500 : 200, strlen(body), body);
        assert(send(fd, response, n, 0) == n);
        close(fd);
    }
    return NULL;
}
static void run_case(int fail) {
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    assert(listener >= 0);
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK), .sin_port = 0 };
    assert(bind(listener, (void *)&addr, sizeof(addr)) == 0);
    assert(listen(listener, 4) == 0);
    socklen_t len = sizeof(addr);
    assert(getsockname(listener, (void *)&addr, &len) == 0);
    server_t server = { .listener = listener, .fail = fail };
    pthread_t thread;
    assert(pthread_create(&thread, NULL, serve, &server) == 0);
    int rc = http_upload_file_chunked("127.0.0.1", ntohs(addr.sin_port),
                                      "/api/worker/jobs/test/result", "/tmp/garlic-upload-test.json", "secret-api-key");
    assert(rc == (fail ? HTTP_UPLOAD_SERVER_ERROR : 0));
    pthread_join(thread, NULL);
    if (!fail) assert(server.saw_json);
    close(listener);
}
int main(void) {
    FILE *file = fopen("/tmp/garlic-upload-test.json", "w");
    assert(file);
    fputs("{\"key1\":\"secret\"}", file);
    fclose(file);
    run_case(1);
    assert(strstr(logs, "status=500"));
    assert(strstr(logs, "code=internal_error"));
    assert(!strstr(logs, "secret-api-key"));
    assert(!strstr(logs, "detail"));
    run_case(0);
    assert(upload_backoff_seconds(0) == 0);
    assert(upload_backoff_seconds(1) == 30);
    assert(upload_backoff_seconds(6) == 600);
    assert(upload_backoff_next(1, 10) == 1);
    assert(upload_backoff_next(1, 0) == 2);
    unlink("/tmp/garlic-upload-test.json");
    puts("upload HTTP test passed");
}
