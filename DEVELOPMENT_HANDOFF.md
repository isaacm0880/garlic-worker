# Garlic Worker development handoff

Audit date: 2026-12-30. Repository: [isaacm0880/garlic-worker](https://github.com/isaacm0880/garlic-worker).

## Repository and PR overview

- `origin`: `https://github.com/isaacm0880/garlic-worker.git`; `upstream`: `https://github.com/earthonion/garlic-worker.git`.
- At audit fetch, `origin/main` is `59dcf6472c31f0f48ac7976a38b34ac57521d416` (`v1.7.9`); `upstream/main` is `797882c` (`v1.7.15`). The fork main is ten commits behind upstream.
- PR [#6](https://github.com/isaacm0880/garlic-worker/pull/6) is OPEN, DRAFT, and unmerged. Head `fix/bounded-ps5-encryption-admission` at `1577c6b59d9c8154a424ed0c8e088622aaa10217`; base `experiment/configurable-workers-mounts` at `4ce26899dce02e4e4a265f9e07402224750c6b45`. Its head currently matches the fork branch.
- This handoff is prepared on `docs/reliability-handoff-2026-12-30`, based on `origin/main`. It is documentation only.

## Reliability findings and evidence

### Bounded encryption admission

PR #6 / `fix/bounded-ps5-encryption-admission` contains the admission work. The documented effective limit is `min(encryptConcurrentWorkers, encryptAdmissionWorkers)`. Admission defaults to two, clamps to 1–4, and is acquired before download/extraction; the independent native encryption gate defaults to two and clamps to 1–4. Cancellation is deferred while an admitted encryption job owns resources. See [PS5_ENCRYPTION_SAFETY.md](PS5_ENCRYPTION_SAFETY.md) and [PR #6](https://github.com/isaacm0880/garlic-worker/pull/6).

The report records 173/173 encryption jobs across admission settings 1–4, including 32-job runs with durations 184.0, 95.7, 80.2 and 56.5 seconds. It also records prior 1/4/8/16-job runs. This was one jailbroken PS5, and the inputs did not cover all sizes/workloads. The new 16-worker defaults were not validated as a complete configuration. The report states decryption and mixed workload remain to be validated; I found no source-backed test result in the accessible repository notes confirming them.

### Native PS5 stall

Diagnostic commits on local branch `investigate/ps5-native-stall-diagnostics` are `58510ca` and `c9a2d0d9f39dd45384806f6adf61f04a2fcb4339`; they are not on GitHub at audit time. The complete investigation is in [PS5_NATIVE_STALL_INVESTIGATION.md](PS5_NATIVE_STALL_INVESTIGATION.md). In the recorded 16-worker incident, 18 jobs completed, two remained active and 12 waited; the server later marked jobs uncertain after connection closure. The captured log has 860 markers, 429 matched pairs and two unmatched outer begins. One worker's first PS5PARAM write ioctl returned success before later read-back progress disappeared; another stopped before the inner PFS mount marker. Neither proves which operation blocked. The console UI/log stream stayed responsive. No OOM or panic was captured.

**Confirmed:** the stall was observed intermittently; a successful earlier run had 1,220 markers / 610 pairs and no unmatched boundary; native gate concurrency two had operated earlier in the failed capture. **Unconfirmed:** exact blocking call, kernel service contention, and a possible `getmntinfo` race on PS5 libc. A timeout/connection close does not interrupt a native call or release its permits. Diagnostic build hardware behavior is unverified. Diagnostics must remain distinct from fixes.

### Other reliability areas

The fork contains pushed branches for TCP download reconnect (`895ac2478ac6f0e9ec02e973d7ad60da8b42a7bd`), listener recovery (`8fae8607f87545f17d1dbcd04c64c16c9eb4bd68`), PS5 staging isolation (`f2174026009e209f2d2bd620ad5a91e033f0503b`), worker stack sizing (`e865b1fd6afdaf92026160e317357166f4cca3a8`) and result acknowledgement handling (`19b158039b8d3897169a92211e5f9a4be10afa50`). These branch names and commits establish that work was published, but the audit did not find a single trustworthy consolidated test report for all requested cases.

The following evidence is **missing or incomplete in GitHub records** and must not be represented as passed: HTTP truncated-body/failed-write outcomes; TCP reuse after failures beyond the narrow reconnect changes; symlink-directory cleanup; cancellation ownership/timeouts across every operation; larger-file and interruption recovery boundaries. The active hardware worktrees contain uncommitted source, scripts and binaries; their results were not published or independently audited here. No exact test outcomes were found for these topics in accessible documentation. See [Reliability task checklist](RELIABILITY_TASKS.md).

Upstream comparison: `upstream/main` is `v1.7.15` at `797882c`. The local branch tips show the fork and upstream have diverged. No controlled regression comparison against `v1.7.15` or the pre-existing baseline was found in published records, so no new regression is asserted here. Issue [#5](https://github.com/isaacm0880/garlic-worker/issues/5) documents the paused native mount directory investigation and explicitly distinguishes confirmed single-worker results from unconfirmed multi-worker symptoms.

## Branch and worktree inventory

Fetched `origin` and `upstream` without merging. Branch pointers observed:

| Local branch | Tip | Remote relation |
|---|---|---|
| `investigate/ps5-native-stall-diagnostics` | `c9a2d0d9f39dd45384806f6adf61f04a2fcb4339` | Local only, two commits past PR #6 |
| `fix/bounded-ps5-encryption-admission` | `1577c6b59d9c8154a424ed0c8e088622aaa10217` | Matches origin and PR #6 |
| `experiment/configurable-workers-mounts` | `e9b43ea5e8b71921888b68ef09648225c93825f0` | Four behind origin branch |
| `feat/configurable-workers` | `59dcf6472c31f0f48ac7976a38b34ac57521d416` | Same commit as origin main |
| `feat/log-rotation` | `94401a1e38cc73c659d5f371c46d125a1c4ee664` | Matches origin |
| `fix/local-listener-recovery` | `8fae8607f87545f17d1dbcd04c64c16c9eb4bd68` | Matches origin |
| `fix/ps5-save-staging-isolation` | `f2174026009e209f2d2bd620ad5a91e033f0503b` | Matches origin |
| `fix/ps5-tcp-worker-stack-4m` | `e865b1fd6afdaf92026160e317357166f4cca3a8` | Matches origin |
| `fix/tcp-download-reconnect` | `895ac2478ac6f0e9ec02e973d7ad60da8b42a7bd` | Matches origin |
| `fix/tcp-result-ack` | `19b158039b8d3897169a92211e5f9a4be10afa50` | Matches origin |
| `main` | `59dcf6472c31f0f48ac7976a38b34ac57521d416` | Matches origin; 10 behind upstream |
| `test/ps5-listener-hardware` | `59dcf6472c31f0f48ac7976a38b34ac57521d416` | Same tip as fork main |
| `test/tcp-ack-download` | `b4a9a449dd8c64149fa507a5683d08f2d82e1350` | Local only |
| `test/tcp-efault-diagnostics` | `d058c4b6fd7d3d70f3ea54ecc5e87174dee3ce3d` | Local only |
| `test/tcp-mount-staging-isolation` | `3540e81da0528a20cda69122406982a29f79c8f1` | Local only |
| `test/tcp-stack4m-diagnostics` | `c7d22f86f2f000186d2e224474a494e4cf53a904` | Local only |
| `docs/reliability-handoff-2026-12-30` | published docs commit | New documentation branch |

Worktrees also include the diagnostics checkout (dirty); clean staging-isolation and listener-recovery worktrees; a listener hardware worktree (many staged/unstaged/untracked edits); three detached PR 8/9/11 hardware worktrees (modified sources, untracked harnesses and artifacts); clean TCP diagnostic/download/integration/mount/stack worktrees; a clean log-rotation worktree; a stack-fix worktree and TCP-ack worktree each with untracked `HARDWARE_TEST.md`; and PR 8/11 review worktrees with modified source and untracked test scripts/artifacts. Four `/tmp` worktree records are prunable because directories are gone. The docs worktree used to publish this handoff is temporary. The exact local paths remain in the original checkout's `git worktree list` output and are intentionally not copied here.

Primary checkout dirty state at audit: modified tracked `src/killswitch.c` and `garlic-worker-ps5.elf`; untracked `artifacts/`; untracked pre-existing `DEVELOPMENT_HANDOFF.md`. None of these were staged or published. The tracked ELF is a generated binary and is excluded. The local handoff contains useful inventory details but may be stale; it remains intact. `git stash list` was empty. Earlier Codex/Luna session state outside accessible files and GitHub cannot be verified; the dirty and detached worktree inventory is the available evidence of additional local work.

## Already on GitHub vs local only

**Published:** PR #6 branch and bounded admission commits; the branch tips listed above that match origin; issue #5; main and its history. The published branch tip does not include native stall instrumentation.

**Local only at audit:** diagnostic commits `58510ca` and `c9a2d0d`; dirty primary checkout changes; all uncommitted hardware worktree files and generated artifacts; four local test branch tips listed above; and the untracked `HARDWARE_TEST.md` files. Source commits were not pushed as part of this handoff.

## Continue safely in a separate worktree

Start from the exact diagnostic commit after fetching:

```sh
git fetch origin upstream
git worktree add -b work/reliability-followup-2026-12-30 \
  ../garlic-worker-reliability-followup \
  c9a2d0d9f39dd45384806f6adf61f04a2fcb4339
cd ../garlic-worker-reliability-followup
git status --short --branch
```

That commit is local until the diagnostic branch is separately published; if unavailable to the new session, use its exact commit through the existing local repository or first publish it only after explicit source review. Do not reuse the primary dirty checkout. Keep diagnostic evidence separate from candidate fixes. Never copy private logs, worker keys, saves, credentials or generated payloads into a report. Record test command, hardware/firmware, input class, outcomes, and limitations for every run. The current diagnostic payload itself has no PS5 hardware validation.

## Open reliability concern

The intermittent native PS5 stall has no confirmed root cause and no complete serialized-native follow-up. Track it in [issue #8](https://github.com/isaacm0880/garlic-worker/issues/8). Other gaps are listed in `RELIABILITY_TASKS.md` and must be addressed with reproducible evidence before being called confirmed defects.
