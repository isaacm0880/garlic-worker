# Reliability investigation checklist

Track evidence before proposing fixes. The published source branches and notes do not currently contain enough evidence to mark every requested reliability area complete.

## Priority 1: Native PS5 stall

- [x] Bound encryption admission and record one-device encryption results (173/173 in the safety report; limited workload coverage).
- [x] Add native operation markers and log-checker host tests in local commits `58510ca` and `c9a2d0d`.
- [ ] Publish diagnostic source commits after separate source review; keep them separate from fixes.
- [ ] On PS5, run `nativeEncryptConcurrentWorkers=1`, admission 2, first 1 then 2 jobs; capture complete markers and app responsiveness.
- [ ] Compare admission 1 and 2 across repeated runs. Do not infer root cause from a missing end marker alone.
- [ ] Record firmware, payload hash, exact config, start/end, outcomes and sanitized trace summary; do not upload raw private logs.

## Priority 2: HTTP and TCP failure recovery

- [ ] Test truncated HTTP request bodies at multiple boundaries and document server status, temp-file cleanup, connection state and retry behavior.
- [ ] Test failed/short writes and disconnects during upload/download; report whether the worker is reusable afterward.
- [ ] Verify TCP reconnect and connection reuse after malformed, interrupted and failed transfers. The pushed reconnect branches are not a consolidated proof for these cases.
- [ ] Keep host socket mocks and PS5 hardware outcomes clearly separated.

## Priority 3: Ownership, cleanup and cancellation

- [ ] Exercise cleanup when directory entries include symlinks and symlinked directories; prove cleanup cannot traverse outside the job root.
- [ ] Test cancellation/timeouts before admission, while queued, during transfer, during native calls and during cleanup. Record which thread owns each descriptor, mount and permit.
- [ ] Never release permits or unmount from another thread while native work may still be active.

## Priority 4: Recovery scope and upstream comparison

- [ ] Define representative larger-file cases and interruption points; record the current test size limits and untested recovery behavior.
- [ ] Compare reproducible cases against upstream `v1.7.15` (`797882c`) and the pre-existing fork baseline. Separate confirmed regressions from existing behavior and environment-specific failures.
- [ ] Update or open focused GitHub issues only for reproduced concerns; link the exact report and evidence commit.

## Completed evidence pointers

- PR #6 bounded admission: https://github.com/isaacm0880/garlic-worker/pull/6 (head `1577c6b59d9c8154a424ed0c8e088622aaa10217`).
- Paused mount-directory hardware investigation: https://github.com/isaacm0880/garlic-worker/issues/5.
- Native stall notes: `PS5_NATIVE_STALL_INVESTIGATION.md`; diagnostic commits are local-only as of this audit (`58510ca`, `c9a2d0d9f39dd45384806f6adf61f04a2fcb4339`).
- Admission/test report: `PS5_ENCRYPTION_SAFETY.md`.
