# How DharaFS works, in five minutes

## A log, not a table

An ordinary filesystem overwrites data in place. If the power fails in the
middle, the file — or the filesystem's own bookkeeping — is half old and
half new.

DharaFS never overwrites. Every write **appends a record** at the end of a
log:

```text
block:   1         2         3         4         5
       [config v1][log line][config v2][tombstone][...free...]
```

- Each record is one or more 512-byte blocks: a 64-byte header (path,
  length, owner, mode, a sequence number and a checksum) and up to 448
  bytes of data per block.
- The **newest** record for a path is the file's content. `config v2` wins
  over `config v1`.
- Deleting writes a **tombstone** record.
- A record is valid only if its checksum matches. A write torn by a power
  cut fails its checksum and is ignored, so the previous version stays the
  current one.

That is the whole crash-safety argument: nothing that was valid is ever
touched, and nothing half-written is ever believed.

## Finding files quickly

Scanning the log for every lookup would be slow, so DharaFS keeps a hashed
**directory index** in RAM (and a snapshot of it on the card at clean
shutdown). The index is only an accelerator: if it is missing or doubtful,
DharaFS falls back to scanning the log.

## Getting space back

Old versions and tombstones are garbage. **Compaction** copies the newest
record of each live path forward and erases what is left behind. It runs
in bounded steps so it never blocks a real-time task for long.

## At boot

DharaFS must find the end of the log and rebuild the index. With a clean
shutdown it reads a checkpoint and is done at once; otherwise a short
forward scan from a saved hint; in the worst case a full scan that runs in
the **background** while reads already work. See
[Boot recovery](../intermediate/04_recovery.md).

## Limits

| | This package |
|---|---|
| One file | 4 KB |
| Path | 32 bytes |
| Log region | up to 2,048 blocks (~900 KB of data) |

Next: [your first program](02_first_program.md).
