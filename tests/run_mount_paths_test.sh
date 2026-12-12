#!/bin/sh
set -eu
binary="$(mktemp "${TMPDIR:-/tmp}/garlic-mount-paths.XXXXXXXX")"
trap 'rm -f "$binary"' EXIT HUP INT TERM
cc -std=gnu11 -Wall -Wextra -Werror -pedantic tests/mount_paths_test.c -o "$binary"
"$binary"
echo "PASS: PS5 native mount path allocation"
