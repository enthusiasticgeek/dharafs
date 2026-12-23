# DharaFS compaction / garbage collection (src/gc.vani)

Ported from the DhruvaOS kernel copy on 2026-12-13 (that copy is where it
was developed and board-tested). The record below is the kernel's design note.

# Compaction policy (RTOS) — 2026-12-13

## What went wrong

DharaFS is a log: every write appends a record, the newest record of a path
wins, and compaction copies each path's newest record to the front of the log
so the rest can be erased. A pass therefore costs O(live data).

Passes used to start on **occupancy**, not on garbage:

- writer assist: past half full, every append owed 8 compaction steps per
  block written (up to 256 steps, ~1 s, with the FS lock held);
- background (task_e): a pass whenever anything was written since the last
  one (bursts of 30 ms every 10 s, 200 ms every 500 ms past 3/4 full);
- ENOSPC: the failing writer ran a whole pass (up to 1000 steps) itself.

On the board (2026-12-13) live data sat at ~50% of the log. The periodic log
writers (profile, security log, kernel log; each line rewrites a 4 KB log
file) kept crossing the half-full line, and every few lines started a full
pass that rewrote ~3700 live blocks to free ~12. That ran for hours: the
shell's `ls` stalled for minutes, the kernel upload over Wi-Fi died, and the
SD card took ~3700 block writes per pass.

## Policy now

1. **Exact garbage accounting.** The directory index keeps each record's
   span (blocks). A new record (write, delete tombstone, or one replayed by
   the recovery / forward scan) that supersedes an indexed one adds the old
   span to a dead-block counter; compaction moving a record does not. When a
   pass completes, everything that was dead when it started is gone.
   Spans are unknown for entries loaded from the index snapshot or after an
   index overflow (LRU eviction); the count is then marked unknown until a
   completed pass re-establishes it.
2. **Gate on every fresh pass** (`dharafs_compact_worth_it`, used by the
   background, writer assist and ENOSPC paths alike): start only when at
   least 32 blocks are dead and either dead >= used/8 (write amplification
   at most ~9x) or free space < 1/8 of the log. Unknown count: once after an
   ENOSPC, or after max(64, used/8) blocks were written since the last pass.
3. **Bounded foreground work.** The writer assist is limited to 20 ms per
   append; the ENOSPC path to 50 ms, after which the write fails and the
   background finishes the pass.
4. **Delete reserve.** The last 16 log blocks take only tombstones, so a
   full log can always record a delete.
5. **Log rotation is a ring.** `dharafs_log_append_raw` reuses the names
   `<name>-0001 .. -000R` (R = retention) instead of a new name per
   rollover plus a delete. That removes one permanent tombstone per
   rollover and the old 9999-rollover limit.
6. `fsstat` prints used / dead / free blocks and the pass counters; the
   `diagnose` line shows outcome 6 = "not worth it".

7. **Tombstones are retired** (added later the same day). A tombstone may
   go once a COMPLETED pass has carried it: that pass dropped every older
   copy of the path and erased the rest of the log before writing its
   checkpoint. Each pass has an id; a carried tombstone is stamped with it
   (its unused owner fields + a "TOMB" marker); the checkpoint records the
   last completed pass id in an extension (bytes 32..39: value + complement,
   outside the DCK3 CRC so older kernels still read the record; they write
   zeros, which only delays retirement). Only a completed pass advances it
   -- a crash, or the recovery scan's checkpoint, keeps the old value. A
   later pass drops a stamped tombstone whose stamp <= that id unless a
   snapshot is live; carried tombstones count as dead so the gate schedules
   that pass. Every pass re-stamps what it carries, so a stale or reused
   stamp cannot outlive one pass. `catchup` forces a pass.

## Measured and deferred

- **Log appends rewrite the whole generation file** (up to 4 KB = 9 blocks
  per line). Measured on the board (idle, profile every 60 s): ~1.8 blocks
  per minute, so with the gate a pass every ~3-4 h (~22k block writes per
  day). Paged log files would cut that several-fold but change what
  `cat /logs/...` shows; not worth it at this rate.
- **Cleaning cost ~ live data.** With the gate a pass writes at most ~9x
  what it frees. Segment cleaning would make the cost follow the dead data;
  an on-disk format change with its own crash-test burden -- deferred.
- **FS calls from real-time tasks**: verified none. The hard-RT tasks
  (task_a..task_d, #[no_heap]) never take the FS lock; only best-effort
  tasks (shell, GC, sshd, UI, the FS request queue, pageable memory) do.

Tests (in the DhruvaOS repo, which runs this package on the board and in QEMU): `test/qemu_dharafs_gc_test.py`, `test/qemu_dharafs_tombstone_test.py`.

## Package API (this repo)

- `dharafs_compact(buf, path_buf, data_buf)` is ONE bounded step (one log
  block, or one erase step). Call it from a background context until
  `dharafs_compact_get_resume_block() == 0 && dharafs_gc_get_erase_cursor() == 0`.
  Before 0.2.0 one call ran a whole pass.
- `dharafs_compact_full(buf, path_buf, data_buf, max_steps)`: one whole pass
  on request (bypasses the gate).
- `dharafs_compact_worth_it(next_block, log_start)`, `dharafs_dead_blocks()`,
  `dharafs_dead_known()`, `dharafs_compact_force_next()`, `dharafs_space_print()`.
- Writer assist is off until the consumer registers buffers with
  `dharafs_gc_assist_bufs_set(buf, path_buf, data_buf)`.
- Writes are refused while the boot recovery scan runs (next_block sits at
  the log end): finish it with `dharafs_recovery_scan_continue` first. Before
  0.2.0 a single-block append had no log-end check and wrote past the log.
- Test: `test/host_test_gc.vani`.
