# garlic-worker

PS4 and PS5 save processing worker for [garlicsaves.com](https://garlicsaves.com). Handles decrypt, encrypt, resign, and re-region operations on jailbroken consoles.

## PS5 native save mount destinations

Each PS5 save worker now uses a dedicated native mount destination under
`/data/garlic-mounts/`: worker slot 0 mounts at `mnt1`, and slot 7 at
`mnt8`. This relocates **native mount destinations**, not the temporary
save-image staging files under `/data/save_files`.

The current upstream-compatible worker limit remains **8**. Support for 32
workers and configurable mount roots is deliberately **out of scope** for this
change. Startup attempts to release known mounts from the previous
`/data/garlic_mnt[_wN]` layout as well as the new destinations; it does not
remove mounted directory contents. New destinations must be real directories,
not symlinks.

Host path tests: `sh tests/run_mount_paths_test.sh`.
Real PS5 testing is required before this change is ready for review,
including normal decrypt/encrypt, unmount failure handling, restart,
stale-mount recovery, 1/4/8-worker concurrency and compatibility with
the staging fixes in [PR #9](https://github.com/earthonion/garlic-worker/pull/9).

## Credits

- [@c0w-ar](https://github.com/c0w-ar) for reverse engineering the PS5 save process
- [@hzhreal](https://github.com/hzhreal) for making HTOS
- [@Team-Alua](https://github.com/Team-Alua) for cecie.nim

