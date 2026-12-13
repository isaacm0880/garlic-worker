#!/bin/sh
set -eu
zip_path=$(mktemp /tmp/garlic-zip-test-XXXXXX.zip)
root_zip=$(mktemp /tmp/garlic-root-test-XXXXXX.zip)
multi_zip=$(mktemp /tmp/garlic-multi-test-XXXXXX.zip)
trap 'rm -f "$zip_path" "$root_zip" "$multi_zip" /tmp/garlic-zip-extract-test' EXIT
python3 - "$zip_path" "$root_zip" "$multi_zip" <<'PY'
import sys, zipfile
with zipfile.ZipFile(sys.argv[1], 'w', compression=zipfile.ZIP_STORED) as archive:
    archive.writestr('file.txt', 'test')
with zipfile.ZipFile(sys.argv[2], 'w', compression=zipfile.ZIP_STORED) as archive:
    archive.writestr('sdimg_SAVE/sce_sys/param.sfo', 'sfo')
    archive.writestr('sdimg_SAVE/data.bin', 'data')
    archive.writestr('sdimg_SAVE/chives.json', '{}')
    archive.writestr('PS5PARAM', 'sidecar')
with zipfile.ZipFile(sys.argv[3], 'w', compression=zipfile.ZIP_STORED) as archive:
    archive.writestr('SAVE_A/sce_sys/param.sfo', 'a')
    archive.writestr('SAVE_B/sce_sys/param.sfo', 'b')
PY
cc -std=gnu11 -w -Isrc -Isrc/ps5 tests/zip_extract_test.c src/zip.c src/util.c \
    -Wl,--wrap=rename -o /tmp/garlic-zip-extract-test
/tmp/garlic-zip-extract-test "$zip_path" "$root_zip" "$multi_zip"
