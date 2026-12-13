#!/bin/sh
set -eu
cc -std=gnu11 -Wall -Wextra -pthread -Isrc -Isrc/ps5 tests/encryption_gate_test.c -o /tmp/garlic-encryption-gate-test
/tmp/garlic-encryption-gate-test
rm -f /tmp/garlic-encryption-gate-test
