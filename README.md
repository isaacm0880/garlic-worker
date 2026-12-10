# garlic-worker

PS4 and PS5 save processing worker for [garlicsaves.com](https://garlicsaves.com). Handles decrypt, encrypt, resign, and re-region operations on jailbroken consoles.

## Configuration (PS5)

Edit `/data/garlic/config.ini` and restart the worker. If the file does not exist, the worker creates a default configuration. Existing configuration files remain valid.

### Complete example

```ini
serverHost=garlicsaves.com
serverPort=80
workerKey=YOUR_WORKER_KEY
pollInterval=60
connectionMode=http
tcpPort=42069
workDir=/data/garlic/work
killPort=8088
concurrentWorkers=4
# saveWorkers=4
httpConcurrentWorkers=1
```

Replace the placeholder with your own worker key. Keep it private. The commented-out `saveWorkers` line preserves server-directed TCP allocation. Lines beginning with `#` or `;` are comments.

### Configuration options

| Option | Default | Description |
| --- | --- | --- |
| `serverHost` | `garlicsaves.com` | Server hostname or IP address, without a URL scheme or path. |
| `serverPort` | `80` | HTTP API port, including HTTP requests used by the worker. |
| `workerKey` | Build-time key, or `changeme` | Authentication key issued by the server. |
| `pollInterval` | `60` | HTTP polling/retry interval in seconds; also used for TCP reconnect delays. Use a positive value. |
| `connectionMode` | `http` | `http` (or `0`) for polling; `tcp` (or `1`) for persistent TCP connections. |
| `tcpPort` | `42069` | Server port for TCP worker connections. |
| `workDir` | `/data/garlic/work` | Base directory for temporary job files and per-worker working directories. |
| `killPort` | `8088` | Local port used by the worker's kill switch. |
| `concurrentWorkers` | `4` | Total TCP worker connections (1–32). Also sets the HTTP worker count unless overridden by a later `httpConcurrentWorkers` entry. |
| `saveWorkers` | Server-directed; fallback `4` | TCP general-purpose worker count (0–total TCP workers). An explicit value overrides server allocation; remaining workers are PPR-only. |
| `httpConcurrentWorkers` | `1` | Number of HTTP polling workers (1–32). Place after `concurrentWorkers` to override its HTTP count. |

### Worker allocation examples

Eight TCP workers, all general-purpose:

```ini
connectionMode=tcp
concurrentWorkers=8
saveWorkers=8
```

Eight TCP workers, four general-purpose and four PPR-only:

```ini
connectionMode=tcp
concurrentWorkers=8
saveWorkers=4
```

Eight HTTP polling workers:

```ini
connectionMode=http
httpConcurrentWorkers=8
```

HTTP workers are not split into general-purpose and PPR-only groups by `saveWorkers`. In TCP mode, `saveWorkers=0` makes every connection PPR-only. PPR processing remains serialised by a mutex. The 32-worker ceiling is experimental, not a guarantee that the console or server can sustain 32 simultaneous save jobs.

### Mount locations

PS5 save mounts use `/data/garlic-mounts/mnt1` through `mnt32`. The parent and individual directories are created automatically. Startup unmounts stale mounts at both the new and legacy `/data/garlic_mnt*` locations without removing files from those directories. Mount paths are not configurable through `workDir`.

## Credits

- [@c0w-ar](https://github.com/c0w-ar) for reverse engineering the PS5 save process
- [@hzhreal](https://github.com/hzhreal) for making HTOS
- [@Team-Alua](https://github.com/Team-Alua) for cecie.nim

