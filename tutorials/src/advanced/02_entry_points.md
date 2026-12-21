# Entry points: encryption, verified I/O, the request queue

The filesystem core is always the same; an *entry point* is a small file
that adds optional parts. Pick one `use`:

| `use` | Media encryption | Verified I/O | Request queue |
|---|:---:|:---:|:---:|
| `src/lib.vani` | your hook (or off) | – | – |
| `src/lib_encrypted.vani` | built in | – | – |
| `src/lib_verified.vani` | your hook | built in | – |
| `src/lib_queued.vani` | your hook | – | built in |
| `src/lib_tier2.vani` | built in | built in | – |
| `src/lib_tier3.vani` | built in | built in | built in |

## Media encryption

Every block is encrypted with ChaCha20-Poly1305 before it is written, with
a per-block counter and authentication tag. A block changed on the card
fails to decrypt — tampering is detected, not just hidden. You provide the
key from your device's key storage.

## Verified I/O

`dharafs_write_verified` stores a SHA-256 digest next to the file;
`dharafs_read_verified` checks it and reports **-3** on a mismatch. Use it
for files whose integrity matters beyond the per-block checksum
(configuration that controls hardware, signed blobs).

## The request queue

With several tasks of different priorities writing, the queue makes the
filesystem serve the highest-priority request first, instead of whichever
task got the lock. It asks your scheduler for the caller's priority
(`current_eff_prio()`) and task id (`current_task_get()`); without a
scheduler, stub both to constants and it behaves as FIFO.

Write your own combination in four lines, following the files in `src/`.

Next: [hardening](03_hardening.md).
