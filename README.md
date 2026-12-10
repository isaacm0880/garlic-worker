# garlic-worker

PS4 and PS5 save processing worker for [garlicsaves.com](https://garlicsaves.com). Handles decrypt, encrypt, resign, and re-region operations on jailbroken consoles.

## Configuration (PS5)

Edit `/data/garlic/config.ini` and restart the worker.

### Basic configuration

```ini
serverHost=garlicsaves.com
serverPort=80
workerKey=YOUR_WORKER_KEY
pollInterval=60
httpConcurrentWorkers=4
```

### Configuration with optional settings

```ini
serverHost=garlicsaves.com
serverPort=80
workerKey=YOUR_WORKER_KEY
pollInterval=60
httpConcurrentWorkers=1
# connectionMode=http
# tcpPort=42069
# workDir=/data/garlic/work
# killPort=8088
# concurrentWorkers=4
# saveWorkers=4
```

Commented settings are optional and use their built-in defaults. Uncomment them to override those defaults. Leaving `saveWorkers` commented preserves server-controlled allocation (fallback: 4). If enabling both worker count settings, place `httpConcurrentWorkers` after `concurrentWorkers` to keep their values independent.

| Option | Default | Description |
| --- | --- | --- |
| `serverHost` | `garlicsaves.com` | Server hostname or IP address. |
| `serverPort` | `80` | HTTP server port. |
| `workerKey` | Build-time key (fallback: `changeme`) | Your worker authentication key. Keep it private. |
| `pollInterval` | `60` | Polling/retry interval in seconds. |
| `connectionMode` | `http` | `http` or `tcp`. |
| `tcpPort` | `42069` | TCP server port. |
| `workDir` | `/data/garlic/work` | Temporary job directory. |
| `killPort` | `8088` | Local kill switch port. |
| `concurrentWorkers` | `4` | Total TCP workers (1–32). |
| `saveWorkers` | Server-controlled (fallback: `4`) | General-purpose TCP workers (0–total). Remaining workers are PPR-only. Leave commented out for server-controlled allocation. |
| `httpConcurrentWorkers` | `1` | Total HTTP workers (1–32). Place after `concurrentWorkers`, which also sets the HTTP count. |

### Examples

**8 TCP workers (4 general-purpose, 4 PPR-only):**

```ini
connectionMode=tcp
concurrentWorkers=8
saveWorkers=4
```

**8 HTTP workers:**

```ini
connectionMode=http
httpConcurrentWorkers=8
```

The 32-worker limit is experimental. PS5 mounts are automatically managed under `/data/garlic-mounts/mnt1` to `mnt32`.

## Credits

- [@c0w-ar](https://github.com/c0w-ar) for reverse engineering the PS5 save process
- [@hzhreal](https://github.com/hzhreal) for making HTOS
- [@Team-Alua](https://github.com/Team-Alua) for cecie.nim

