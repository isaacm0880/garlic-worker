# Native encryption stall investigation (local draft)

## Evidence available

The reported 16-worker run completed 18 jobs, then left two encryption jobs active and 12 waiting for admission. The server closed their connections roughly 149 seconds after acknowledgement and marked them uncertain. The PS5 UI and log stream stayed responsive. An inspected 2,355-line capture had 860 native markers, 429 matched pairs and exactly two unmatched outer markers. The capture ends with repeated admission waits, so it does not itself show a later recovery or shutdown. The private log is not included in this repository.

Worker 12 entered `finalize_sfo` at line 2314. Its PS5PARAM write ioctl (`0x80189112`) returned `ret=0 result=0 errno=0` at line 2319, but no second PS5PARAM ioctl begin or outer `finalize_sfo after` marker followed. Worker 14 logged the outer `mount_pfs before` marker at line 2318, but **no** `Native PFS mount begin` marker. Thus neither worker is proven to have blocked inside the mount syscall or the first PS5PARAM ioctl. Native admission was 2 and encryption admission was 2 with 12 waiting; both active jobs kept their permits.

An earlier successful capture had 610 matched native marker pairs and no unmatched marker. For 61 jobs with outer markers, mount duration was 24–31 ms and SFO finalisation duration was 19–22 ms. In the failed-run capture, 43 completed mounts took 23–31 ms and 42 completed SFO finalisations took 20–27 ms. There were 17 native-gate entries at active=2 before the stall, so concurrency 2 had worked earlier in the same capture. These are baselines, not proof about the two stalled calls. Captures remain local and are not published.

## Code path and assessment

`worker_tcp_thread` acquires admission before creating a work directory. `process_encrypt_single` acquires the native gate before PFS creation. With both limits set to 2, two jobs can overlap throughout native work. The gate mutexes are released before a native call, and the lock order is admission then native. PPR derive has a separate mutex. No userspace lock cycle was found between these gates.

After the successful PS5PARAM write ioctl, `ps5param_ioctl` logs the result, updates a thread-local preferred device, calls `close(fd)`, and returns. `ps5param_write_sfo` then calls `ps5param_read_sfo` for read-back. Before the next ioctl begin marker, that path elevates credentials, opens `/dev/pfsctldev` (or a fallback device), and zeroes a thread-local buffer. A stall in device close, credential operations, device open, or logging remains possible. The successful first ioctl is specifically excluded as the blocking call.

Between outer `mount_pfs before` and inner `Native PFS mount begin`, `save_mount_new` runs `mount_slot_ready`, process credential operations, optional sealed-key recovery through `/dev/pfsmgr` (`open`, `ioctl`, `close`), option initialisation, and a second `mount_slot_ready`. Each mount-slot check performs startup-lock file checks, `getmntinfo`, and `statfs`. The local input ZIP used by the stress script contains five files and no `PS5KEY`; the failed-run log also reports five extracted files. If it is the same input, the sealed-key recovery path was taken. Worker 14 had not reached `sceFsMountSaveData` when the last reported marker was emitted.

PFS mount/unmount and PS5PARAM/CoW ioctls use kernel services shared beyond this process. The worker has no documented guarantee that their preparatory operations are safe concurrently on firmware 13.60. Shared kernel service state could block both workers, but the precise syscall or lock is unproven. The PS5 mount table check calls `getmntinfo`, whose [FreeBSD implementation uses an internal static buffer](https://man.freebsd.org/cgi/man.cgi?manpath=FreeBSD+14.1-RELEASE+and+Ports&query=getmntinfo&sektion=3); PS5 libc behaviour is unverified. Concurrent calls are a possible userspace race. The per-worker mount handle and SFO buffers are thread local. No userspace mutex held by worker 12 is acquired by worker 14 in these paths; the gate mutexes are released before processing. Continued log messages from other workers make an indefinitely held log mutex unlikely.

An encryption worker disables pthread cancellation until its job finishes. Closing its TCP connection does not interrupt a native syscall or release its admission/native permits. A watchdog must not release the permits or unmount from another thread while the native call may still be active. The receive timeout explains the `uncertain` statuses but not the initial absence of native progress.

## Minimal safe next step

Do not retry the uncertain jobs automatically or deploy a new payload. Before another stress run, use the existing `nativeEncryptConcurrentWorkers=1` override with admission 2 to serialize encryption native sections while retaining bounded input preparation. Start with one and two jobs, check application launches and complete marker pairs, then increase submissions gradually. An admission-1 run is a stronger isolation control. Prior admission-1 testing passed, but a prior admission-2 run also passed, so the failure may be intermittent. Neither setting proves kernel safety, and decrypt/resign native operations remain outside this encryption gate.

The separate local diagnostic branch adds narrow `[NativeDiag]` begin/end markers around `close(fd)` after the first PS5PARAM ioctl, read-back credential elevation, read-back device `open`, each `mount_slot_ready` subcall, mount-table queries, and sealed-key recovery through `/dev/pfsmgr`. Markers carry worker/job IDs, operation, monotonic time, duration, result and errno where meaningful. They are logged without holding a gate mutex and do not add an fsync at each marker. PS5 encryption has credential elevation but no credential-restoration call; no restoration behavior was added. If a future diagnostic payload is approved, a separate watchdog could report the last stage without trying to cancel or unmount a blocked worker. Kernel thread stacks or wait-channel data, if obtainable safely, would distinguish userspace waits from blocked syscalls. The local `tools/analyze_native_stalls.py` checker reports unmatched markers in this capture and the last marker per worker. Do not treat a missing end line as proof of a kernel stall if a capture is truncated.

## Diagnostic completion (2026-12-16)

The investigation branch retains the bounded-admission branch's native calls,
ordering, gate limits, locking and cleanup. It adds explicit read/write elevation
boundaries (`ps5param_elevate_read` / `ps5param_elevate_write`) around the existing
credential subcall markers. These void-helper boundaries report completion as
result 0; the nested credential markers report actual return/error values. There
is no PS5PARAM credential-restoration call in the base implementation, so there
is no restoration boundary to instrument and no restoration was introduced.
`mount_options_prepare` covers zeroing, native option initialisation and budget
assignment, with the existing `mount_options_init` pair nested inside it.

The diagnostic clock/logger helpers are shared with a host regression test that
checks worker/job/operation metadata, monotonic durations, return/error output,
errno preservation when clock/logging clobber it, absent job context and clock
failure. The checker reports unmatched begins **and ends**, keeps job boundaries
separate on worker reuse, and prints the last native/diagnostic operation per
worker. Seven Python tests cover nested, concurrent, repeated, truncated and
empty captures. `make test` runs these along with the existing regression suites.
The complete failed capture still yields 860 markers, 429 matched pairs and the
two outer boundaries above; the successful baseline yields 1,220 markers, 610
matched pairs and no unmatched boundaries.

Build separately with:

```sh
make ps5 PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk/ps5-payload-sdk \
  PS5_OUTPUT="$PWD/artifacts/garlic-worker-ps5-native-stall-diag-20261216.elf"
```

Build from a clean source snapshot to exclude unrelated local kill-switch edits.
Keep previous ELF artifacts, the bounded-admission branch and draft PR #6 intact.
This diagnostic build has not been exercised on PS5 hardware.
