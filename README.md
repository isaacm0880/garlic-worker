# garlic-worker

PS4 and PS5 save processing worker for [garlicsaves.com](https://garlicsaves.com). Handles decrypt, encrypt, resign, and re-region operations on jailbroken consoles.

## Configuration (PS5)

Edit `/data/garlic/config.ini` and restart the worker. Concurrency settings are optional; existing configuration files remain valid.

### Basic configuration

```ini
serverHost=garlicsaves.com
serverPort=80
workerKey=YOUR_WORKER_KEY
pollInterval=60
connectionMode=tcp
```

`connectionMode` defaults to `http`. In TCP mode, `tcpPort` defaults to `42069`. The work directory defaults to `/data/garlic/work` and the local kill switch port to `8088`.

### Advanced Configuration

Use these settings only when tuning a specific console or server. Omitted settings use the built-in defaults. An explicit `saveWorkers` overrides the server's TCP allocation; if omitted, the server can supply its allocation and 16 is the fallback. A zero `saveWorkers` makes all TCP connections PPR-only.

| Setting | Default | Accepted range | Purpose |
| --- | ---: | ---: | --- |
| `concurrentWorkers` | 16 | 1–32 | Total TCP connections. |
| `saveWorkers` | 16 fallback | 0–32, capped by total | TCP connections accepting save jobs; remaining connections are PPR-only. |
| `httpConcurrentWorkers` | 16 | 1–32 | HTTP polling workers. |
| `encryptConcurrentWorkers` | 16 | 1–32 | Older encryption job limit; admission below is an additional cap. |
| `encryptAdmissionWorkers` | 2 | 1–4 | Complete encryption pipelines, including download and extraction. |
| `nativeEncryptConcurrentWorkers` | 2 | 1–4 | Native PFS creation, mount, copy, unmount, CoW and SFO finalisation sections. |

For compatibility, an explicit `concurrentWorkers` also sets the HTTP count unless `httpConcurrentWorkers` appears later in the file. Native concurrency is independent of these settings and never increases because another limit was raised. The effective encryption pipeline cap is the lower of `encryptConcurrentWorkers` and `encryptAdmissionWorkers`; the native gate further caps native sections. Invalid numeric text retains the previous/default value; out-of-range numbers are clamped and logged.

Admission is acquired before the encryption work directory and input download, and released after cleanup. Decrypt, resign, reregion, keyset and PPR derive jobs remain outside the admission gate. Queued TCP encryption jobs use the existing `log` frame about every 30 seconds while waiting, outside binary transfers. See [PS5 encryption safety](PS5_ENCRYPTION_SAFETY.md) for hardware results and remaining risks.

Single-save PS5 encryption extracts an enclosing save folder directly into the job input directory, avoiding directory renames during processing.

PS5 save mounts use `/data/garlic-mounts/mnt1` through `mnt32`. The parent and individual directories are created automatically. Startup stops if it finds an occupied or unverifiable native mount slot; it does not unmount another process's mounts.

## Credits

- [@c0w-ar](https://github.com/c0w-ar) for reverse engineering the PS5 save process
- [@hzhreal](https://github.com/hzhreal) for making HTOS
- [@Team-Alua](https://github.com/Team-Alua) for cecie.nim

