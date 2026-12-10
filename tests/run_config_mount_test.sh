#!/bin/sh
set -eu
cc -std=gnu11 -Wall -Wextra -Isrc -Isrc/ps5 tests/config_mount_test.c src/config.c -o /tmp/garlic-config-mount-test
/tmp/garlic-config-mount-test
rm -f /tmp/garlic-config-mount-test
