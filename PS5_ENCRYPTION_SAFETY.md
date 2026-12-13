# PS5 encryption admission and native safety

## Findings

Confirmed from the source: `worker_tcp_thread` and `worker_http_thread` previously entered the job gate with `encryptConcurrentWorkers=32`. `process_encrypt_multi` and `process_encrypt_single` download and extract input before calling `native_encrypt_enter`. This permits 32 downloads, ZIP extractions and temporary work trees with the reported configuration. `process_encrypt_single` holds the native gate from image geometry handling through PFS creation, native mount, file copy, unmount, CoW conversion and SFO finalisation. `finalize_ps5_sfo` can call `ps5param_write_sfo`, which issues `/dev/pfsctldev` or fallback device ioctls; CoW conversion also uses `/dev/pfsctldev`. These are within the native gate for encryption. The last logged `finalize_sfo` is only the last observed stage; it does not establish the hang's cause.

`save_mount_new`, `save_mount_new_ps4` and `save_unmount` use thread local mount ownership and per worker mount paths. They verify ownership and mount table state before unmounting, and ambiguous results halt further native work. `g_legacy_creation`, SFO buffers and the preferred PS5PARAM device are thread local. The startup lock prevents another instance of this worker using the same mount namespace. These protections must remain in place.

The process still shares kernel PFS and save data services with PS5 applications. Whether a particular ioctl or native service monopolizes a kernel lock, exhausts a service pool, or deadlocks under load is **unconfirmed**. No OOM or panic was captured. The console symptoms are consistent with kernel service or resource contention, but the log cannot distinguish those causes. Decrypt and resign native operations do not use the encryption native gate; mixing them with encryption still needs hardware validation.

## Resource and lock model

Admission is acquired immediately after the job frame is parsed, before the work directory, ZIP download, extraction, image creation or native calls. The effective cap is `min(encryptConcurrentWorkers, encryptAdmissionWorkers)`. The new setting defaults to 2 and is clamped to 1–4. A config retaining `encryptConcurrentWorkers=32` therefore permits only two expensive encryption pipelines by default. Non encryption jobs do not take this gate. Admission is released after result handling and work directory cleanup, including error paths. Cancellation is deferred during an admitted encryption job so it cannot strand a mount or permit. A failed TCP progress send while waiting abandons that unadmitted job and reconnects.

The native gate is acquired after input extraction and released after finalisation, or after owned mount cleanup on error. It defaults to 2 and is independently clamped to 1–4; changing the TCP, HTTP or admission limits cannot raise it. Gate mutexes protect counters and condition variables only. Logging and network sends occur after releasing those mutexes. The order is admission, then native; no path acquires them in reverse. The PPR derive lock is separate and never held with either gate. Mount ownership is per worker; admission does not change mount path assignment.

Each TCP/HTTP worker has a 1 MiB stack. ZIP extraction uses a 64 KiB stack buffer and a ZIP file descriptor; ZIP creation allocates 4096 entries of roughly 536 bytes (about 2.2 MiB) and uses another 64 KiB buffer. HTTP chunked upload allocates a 5 MiB buffer. TCP transfer uses a 64 KiB buffer. There are also thread local SFO buffers of 32 KiB each, a 64 KiB HTTP response, temporary images sized to the source geometry, and input/output image copies on disk. No memory mapped regions were found in the worker sources. `getrusage`, free `/data` space and a bounded file descriptor count are logged at admission and native transitions. These numbers are process level snapshots, not per job memory measurements.

## Progress and timeout

An admitted job can still spend over 120 seconds in a single native call or a long file transfer. A queued TCP job sends an existing `log` JSON frame at admission and roughly every 30 seconds thereafter. This is outside binary transfers and uses the existing protocol. It may keep the server receive timer active if the server counts log frames as activity. This assumption must be checked against the private server during staged testing. No new heartbeat frame was added. The server timeout is unchanged.

## Hardware validation of the bounded-admission build

The bounded-admission build was tested on one jailbroken PS5 with 32 TCP workers. All reported encryption jobs completed, and normal PS5 applications continued launching after the completed tests. The earlier unrestricted build had experienced a partial system hang during 32 simultaneous encryption submissions; the bounded build did not reproduce that symptom.

| Admission | Completed | Duration | Throughput |
| ---: | ---: | ---: | ---: |
| 1 | 32/32 | 184.0 s | 10.44 jobs/min |
| 2 | 32/32 | 95.7 s | 20.06 jobs/min |
| 3 | 32/32 | 80.2 s | 23.94 jobs/min |
| 4 | 32/32 | 56.5 s | 34.00 jobs/min |

Additional 1-, 4-, 8- and 16-job runs passed at the applicable admission limits, for **173/173 successful encryption jobs** overall. The tested inputs did not represent all save sizes or workloads. The exact cause of the original hang remains unconfirmed, and these results do not establish universal stability. The new 16-worker defaults and independent native default of 2 have not been validated as a complete default configuration on hardware.

## Remaining PS5 test plan

1. Back up the existing ELF and config. Use `encryptAdmissionWorkers=1` and `nativeEncryptConcurrentWorkers=1`. Submit one PS5 encryption job and verify its output and that a PS5 app launches during and after processing.
2. Submit two jobs together at admission 1. Confirm one waits, periodic TCP log frames arrive, both finish, no mount remains owned, and applications still launch. Repeat with four jobs.
3. If all stages pass, test eight then sixteen submitted jobs at admission 1. Watch free `/data` space, max RSS, file descriptors, per stage durations, application launch and worker connection state. Stop immediately if applications hang or native calls stall.
4. Validate the newly proposed 16-worker defaults separately. Then test decryption, mixed workloads, larger saves and sustained operation. Change native concurrency independently and observe app launch during processing.
5. Test a TCP disconnect during a queued job and during an active native job. For the latter, verify the worker completes owned mount cleanup and that the server marks/retries the job safely. Test worker shutdown only after no native call is active unless a controlled recovery procedure is available.

Host simulations exercise gate limits and cleanup but cannot establish hardware safety. In particular they cannot reproduce PS5 PFS kernel locks, save service pool limits, firmware 13.60 behaviour or HTOS server timeout handling.
