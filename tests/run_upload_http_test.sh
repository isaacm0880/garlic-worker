#!/bin/sh
set -eu
cc -std=gnu11 -Wall -Wextra -pthread -Isrc -DWORKER_VERSION='"v1.7.9"' \
    tests/upload_http_test.c src/ps5/http.c src/json.c -o /tmp/garlic-upload-http-test
/tmp/garlic-upload-http-test
rm -f /tmp/garlic-upload-http-test
