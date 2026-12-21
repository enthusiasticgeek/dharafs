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

Write a clean-shutdown checkpoint before power-off; then every normal boot
takes the fast path, and the full scan only happens after a real power cut.
Today that means calling `dharafs_checkpoint_write(...)` (`src/checkpoint.vani`)
with the current log state, as DhruvaOS's `shutdown` command does — a
one-call `dharafs_shutdown()` for consumers is planned. Until you add it,
every boot after a stop takes tier 2 or 3: still correct, just slower.

That completes the intermediate part. Next:
[porting](../advanced/01_porting.md).
