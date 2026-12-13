#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
test_dir="$(mktemp -d /tmp/garlic-native-mount-test.XXXXXXXX)"
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM
"${CC:-cc}" -std=gnu11 -O2 -Wall -Wextra -Werror -pthread -Isrc -Isrc/ps5 \
  tests/native_mount_safety_test.c -o "$test_dir/native_mount_safety_test"
"$test_dir/native_mount_safety_test"
