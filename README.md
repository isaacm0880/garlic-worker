# garlic-worker

PS4 and PS5 save processing worker for [garlicsaves.com](https://garlicsaves.com). Handles decrypt, encrypt, resign, and re-region operations on jailbroken consoles.

## Worker allocation (PS5)

Edit `/data/garlic/config.ini` and restart the worker. Existing configuration files remain valid.

```ini
connectionMode=tcp
concurrentWorkers=32
saveWorkers=4
```

`concurrentWorkers` sets the total TCP connections (default 4, range 1–32). `saveWorkers` sets how many of those connections accept every operation; the rest advertise only `ppr_derive`. Its range is 0 through `concurrentWorkers`, so `saveWorkers=0` makes every connection PPR-only. An explicit `saveWorkers` overrides the allocation sent by the server. If omitted, the server controls allocation when it sends one; otherwise the default is four, capped at the total connection count.

`httpConcurrentWorkers` controls HTTP polling workers (default 1, range 1–32). HTTP operation handling is unchanged. The older `concurrentWorkers` setting also sets the HTTP count unless `httpConcurrentWorkers` appears later in the file.

PS5 save mounts use `/data/garlic-mounts/mnt1` through `mnt32`. The parent and individual directories are created automatically. Startup unmounts stale mounts at both the new and legacy `/data/garlic_mnt*` locations without removing files from those directories.

## Credits

- [@c0w-ar](https://github.com/c0w-ar) for reverse engineering the PS5 save process
- [@hzhreal](https://github.com/hzhreal) for making HTOS
- [@Team-Alua](https://github.com/Team-Alua) for cecie.nim

