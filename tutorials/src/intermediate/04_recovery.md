# Boot recovery and the background scan

At mount, DharaFS must know where the log ends and rebuild its index. It
tries, in order:

1. **Checkpoint** (clean shutdown): a saved end-of-log position plus an
   index snapshot. Mount is immediate.
2. **Write-cursor hint** (unclean stop): a short, bounded forward scan from
   the last saved position.
3. **Full scan** (neither is usable): `dharafs_init` starts a background
   scan and **returns at once**.

During a background scan reads already work for paths the scan has reached,
and writes return **-3**. Your system keeps booting instead of waiting.

## Driving the scan

With a scheduler, call it from a low-priority task with a time budget per
call:

```vani
let scratch: mut ref i64 = dharafs_alloc_bytes(512);
while dharafs_recovery_active_get() == (1 as u32) {
  let _ = dharafs_recovery_scan_continue(scratch, dharafs_recovery_scan_budget_us());
  // yield / sleep here, so higher-priority tasks run
}
```

Without one (a host program, a simple main loop), loop until it finishes,
as the examples do.

## Make clean shutdowns the normal case

Call `dharafs_shutdown()` before power-off or a reboot; then every normal
boot takes the fast path, and the full scan only happens after a real power
cut:

```vani
let r: i64 = dharafs_shutdown();
// 0  clean: the next dharafs_init() skips the scan (tier 1)
// 1  checkpoint written, but the index snapshot failed: the next boot scans
// <0 the checkpoint write failed (I/O error)
```

It flushes the cached metadata (bad-block bitmap, suspect table, ECC and
wear caches), saves the index snapshot, and writes a fresh checkpoint marked
clean only if the snapshot was saved. Nothing else may write while it runs
(hold your file-system lock), and nothing should write after it. Without it,
every boot after a stop takes tier 2 or 3: still correct, just slower.
`test/host_test_hardening.vani` calls it and then boots again from tier 1.

That completes the intermediate part. Next:
[porting](../advanced/01_porting.md).
