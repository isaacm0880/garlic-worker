#!/bin/sh
set -eu
cc -std=gnu11 -Wall -Wextra -Isrc -Isrc/ps5 tests/flatten_test.c \
    src/ps5/flatten.c src/json.c -o /tmp/garlic-flatten-test
/tmp/garlic-flatten-test
rm -f /tmp/garlic-flatten-test
