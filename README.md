<p align="center">
  <img src="docs/images/dharafs-logo.png" alt="DharaFS" width="240">
</p>

# dharafs

**Tutorials:** [https://enthusiasticgeek.github.io/dharafs/](https://enthusiasticgeek.github.io/dharafs/) — step-by-step guides from beginner to advanced, with an FAQ.

Kernel-agnostic, log-structured, append-only filesystem for the [vāṇी compiler](https://github.com/enthusiasticgeek/vani-compiler).

## Bottom line

**DharaFS keeps the small data a device must never lose (settings, keys,
logs, crash records, small files) intact through any power cut, on a plain
SD card, with bounded time per call and no OS required.** Every file is
afterwards its old version or its new one, never half-written.

- **Use it for:** configuration, WiFi credentials and device keys
  (optionally encrypted), event / audit / crash logs, update state, small
  data files (4 KB each here, 20 KB in DhruvaOS).
- **Not for:** video, music, photos, datasets (megabytes and up), a card a
  PC must read, a Linux root file system, raw NAND without a block layer.
  Keep those in another partition or store next to DharaFS (see "Limits"
  below and the [why / when-not page](tutorials/src/why.md)).
- **Why not FAT32, ext4, UBIFS, JFFS2 or LittleFS?** FAT32 can be damaged by
  a power cut; ext4 needs Linux; UBIFS and JFFS2 need raw flash, not SD
  cards; LittleFS is the closest relative and more proven, but has no
  permissions, encryption or ECC built in. DharaFS combines crash safety,
  BCH ECC, per-file permissions, authenticated encryption and a recovery
  that never blocks boot, with compiler-checked stack and time bounds.
  The full comparison table, examples and the reasons **not** to choose
  DharaFS are in [Why DharaFS, and when not to use it](tutorials/src/why.md).

**The name:** धारा (*dhārā*, ध + ा + र + ा) is Sanskrit for a stream or
steady flow: a log-structured file system is one stream of records that
only flows forward. Its near-twin धरा (*dharā*) means the earth, "the one
who holds", from the root धृ (*dhṛ*), to hold or bear. It was written for
[DhruvaOS](https://github.com/enthusiasticgeek/dhruvaos) (ध्रुव, the pole
star).

Extracted from [Dhruva OS](https://github.com/enthusiasticgeek/dhruvaos), where this same logic
has run under extensive regression testing (real-hardware-shaped SD card round trips, a
70/70 simulated-power-loss torn-write sweep, ASAN/UBSAN-clean host-process runs) across many
rounds of development.

## Which entry point: Tier 1, 2 or 3?

| Choose | When | Adds | You provide | Example (runs on your PC) |
|---|---|---|---|---|
| **Tier 1** `src/lib.vani` | power-loss-safe files are all you need: the medium stays inside the device, one task writes at a time | -- | the always-needed seams (block I/O, clock, allocator, log, layout) and `runtime/dharafs_crypto_off.vani` | [01_hello](tutorials/examples/01_hello.vani), [06_port_template](tutorials/examples/06_port_template.vani) |
| **Tier 2** `src/lib_tier2.vani` | the medium can be removed and read by others (an SD card), or files must not be changed unnoticed | ChaCha20-Poly1305 per block (a changed block is refused), SHA-256 verified I/O (a changed file reads as -3) | Tier 1's seams, and a key or passphrase from your key store | [04_tier2_encrypted](tutorials/examples/04_tier2_encrypted.vani) |
| **Tier 3** `src/lib_tier3.vani` | several tasks of different priorities write: the most urgent write must not wait behind routine ones | Tier 2, plus an 8-slot priority queue (0 = most urgent, ties in submission order; full = refused, never blocking) | Tier 2's, and `current_eff_prio()` / `current_task_get()` from your scheduler | [05_tier3_queue](tutorials/examples/05_tier3_queue.vani) |

The single-feature entry points (`lib_encrypted`, `lib_verified`,
`lib_queued`) sit between these; the walkthrough is in
[Entry points](tutorials/src/advanced/02_entry_points.md), and porting to your
own medium starts from [06_port_template](tutorials/examples/06_port_template.vani)
([Porting](tutorials/src/advanced/01_porting.md)). `sh test/run_examples.sh`
runs every example on both backends against its expected output.

## Limits -- read this before choosing DharaFS

DharaFS is built for the data an embedded device must never lose:
configuration, keys, logs, crash records, small firmware blobs and data files.
Every write is a checksummed, append-only record, so a power cut never leaves a
half-written file. It is **not** a general-purpose filesystem for large media.

| Limit | This package | DhruvaOS's in-kernel copy |
|---|---|---|
| One file | **4 KB** (`dharafs_file_max_len`) | **20 KB**; large data goes in streams (4 KB segments behind a manifest), format limit 16 MB |
| Path length | 32 bytes | 32 bytes (streams: 26) |
| Whole filesystem (log region) | at most 2,048 blocks of 512 bytes, ~900 KB of file data (448 data bytes per block) | 7,599 blocks, ~3.3 MB of file data |
| Card size used | only the blocks your layout gives it; the rest of the card is yours | a fixed region; the rest of the card holds kernel slots and other regions |

Old versions occupy space until garbage collection reclaims them, and
replacing a large file needs room for both versions until the new one is
committed, so plan on using about half of the log for live data.

**Files of tens of MB to hundreds of GB (media, datasets, recordings) do not
fit.** The log region is scanned at boot when the checkpoint and index cannot
be used, so it is kept small on purpose: boot time and real-time behaviour
depend on it. For bulk data, keep DharaFS for the small critical data and put
the large files in a separate store on the rest of the card (a raw extent
area or a FAT32/exFAT partition), indexed from DharaFS if needed. **This
package does not include such a store** -- choosing and implementing it is
the device's job. DhruvaOS does it with its own format (not FAT32, ext4 or
NTFS, and not DharaFS): its bulk store
([docs/BULK_STORE.md](https://github.com/enthusiasticgeek/dhruvaos/blob/main/docs/BULK_STORE.md)).
It keeps files of any size up to 2 TiB in their own partition, written in
write-once units with a CRC per block. Its catalog is a handful of DharaFS
files, so committing a large file is one atomic DharaFS write.

## Add to your project

```toml
# vani.toml
[deps]
dharafs = { registry = "kosh", version = "^0.1" }
```

```sh
vanic add dharafs
vanic build
```

`vanic add` resolves to `src/lib.vani` (Tier 1, below) by default. Want real media
encryption, verified I/O, and/or the FS request queue built in? See "Choosing an entry
point" below — those are a different file within this same package, not a different
dependency.

## Architecture: one core, composable entry points

The actual filesystem logic lives in `src/core.vani` and is never duplicated. Everything
else -- media encryption, verified I/O, the FS request queue -- is a separate file that adds
to it. An *entry point* is just a small file that `use`s the pieces you want:

| Entry point | Core FS | Media encryption | Verified I/O | FS request queue |
|---|:---:|:---:|:---:|:---:|
| `src/lib.vani` (Tier 1, default) | Yes | consumer-provided hook | No | No |
| `src/lib_encrypted.vani` | Yes | **built in** | No | No |
| `src/lib_verified.vani` | Yes | consumer-provided hook | **built in** | No |
| `src/lib_queued.vani` | Yes | consumer-provided hook | No | **built in** |
| `src/lib_tier2.vani` (Tier 2) | Yes | **built in** | **built in** | No |
| `src/lib_tier3.vani` (Tier 3, full) | Yes | **built in** | **built in** | **built in** |

This is possible because vāṇी resolves function names globally, flat, at compile time: a
real `fn` body and an `extern "C" fn` declaration of the same name can't coexist in one
compiled program. `core.vani` therefore never declares the three media-encryption hook
functions itself -- whichever entry point you `use` completes that decision for you, which
is what makes all six combinations buildable from the same unmodified core. Want a
combination not listed (say, encryption + the queue, no verified I/O)? Write your own 4-line
entry point following the same pattern as the ones in `src/` -- that's the point of this
architecture, not a gap in it.

## What you get (all entry points)

Fixed 512-byte records, raw block numbers, a checksum + monotonic sequence number per
record, log-structured (every write appends; nothing is ever modified in place):

| Area | Functions |
|---|---|
| Core I/O | `dharafs_init`, `dharafs_append`, `dharafs_read`, `dharafs_write_raw_checked`, `dharafs_delete`, `dharafs_rename` |
| Metadata | `dharafs_stat`, `dharafs_chmod`, `dharafs_chown`, permission checks (owner/group/other, root bypass) |
| Directories | `dharafs_list_dir`, `dharafs_list` (prefix query) |
| Directory index | A hashed, O(1)-lookup accelerator over the log (`dirindex_*`) — a miss just falls back to the same full log scan the code always did, so it's included unconditionally rather than being an optional feature |
| Snapshots | `dharafs_snapshot_create`, `_delete`, `_read` — pin a sequence number and read the filesystem as of that point |
| Transactions | Append-only semantics make every write crash-atomic: a torn write during append leaves the previous version intact, never a half-written one |

## Hardening round: BCH ECC, bad-block tracking, and three-tier boot recovery

Ported from Dhruva OS's own ~2 months of real-hardware SD-reliability work (two different
real SD cards died after a few months of testing; root-caused to wear concentration on a
handful of fixed, high-frequency-rewrite metadata blocks, not a controller bug). Unlike media
encryption/verified I/O/the FS request queue, this is **always bundled into every entry
point** (`src/hardening.vani`, `use`d by all six `lib*.vani` files) — not a toggleable
feature. The reasoning matches the hashed directory index's own precedent above: every piece
has a provably-safe fallback (ECC/bad-block tracking only ever degrade a failure into a
plain checksum-failure error, never trust corrupted data; the checkpoint/write-cursor fast
paths fall back to a full scan on any doubt), so it's safer to include unconditionally than
to make optional with a real cut risk.

- **Per-block BCH(t=8) ECC** (`src/ecc.vani`, via a real dependency on
  [`vani-galois`](https://github.com/enthusiasticgeek/vani-galois)) — transparently verifies
  and corrects up to 8 bit errors per 512-byte block on every read, hooked into
  `dharafs_block_read_raw`/`_write_raw`. A result with more than 8 errors fails closed (never
  returns corrupted data as if it were good).
- **Two-tier bad-block classification** (`src/badblock.vani`, `src/suspect.vani`) — a first
  I/O failure only *suspects* a block (most real-world SD wedges are a transient controller
  hiccup, not permanent media damage); only a second, independently-persisted failure
  confirms it bad. A successful access forgives a pending suspicion.
- **Three-tier boot recovery** (`src/checkpoint.vani`, `src/recovery.vani`) — Tier 1 (a
  clean-shutdown checkpoint + dirindex snapshot skip the scan entirely; write one with
  `dharafs_shutdown()` before power-off or reboot), Tier 2 (an unclean
  exit's own write-cursor hint + a short bounded forward-scan), Tier 3 (neither fast path
  applies: `dharafs_init()` arms a background scan state machine and returns almost
  instantly — see "Driving the background recovery scan" below — rather than blocking on a
  background-shaped concern on your boot path, following Dhruva OS's own RTOS-grade finding
  that even a *bounded time budget* for an exhaustive scan isn't the right fix).
- **NAND-FTL wear tracking** (`src/wear.vani`) — P/E-cycle counts and factory-bad status per
  erase unit; standalone infrastructure for a future wear-leveling policy, not yet wired into
  any write-path decision (matching Dhruva OS's own current state).
- **N-way rotating metadata pools** — checkpoint, write-cursor, the bad-block bitmap, and the
  suspect table each live in an 8-way rotating pool (highest-valid-generation-wins tiebreak)
  rather than a single fixed block, spreading the wear from their own high rewrite frequency
  across 8 physical blocks instead of concentrating it on one.

### Driving the background recovery scan

`dharafs_init()` never runs an exhaustive scan inline — when neither Tier 1 nor Tier 2
applies, it arms `dharafs_recovery_active_get()`-tracked state and returns almost instantly,
leaving `dharafs_recovery_scan_continue(scratch_buf, budget_us)` for you to drive to
completion:

```
let scratch: mut ref i64 = dharafs_alloc_bytes(512);
while dharafs_recovery_active_get() == (1 as u32) {
  let _ = dharafs_recovery_scan_continue(scratch, dharafs_recovery_scan_budget_us());
}
```

- **A consumer with a real scheduler** calls this periodically from a background task —
  this reproduces Dhruva OS's own non-blocking-boot-path property exactly (that's the whole
  point of this design; see `src/recovery.vani`'s own header comment for why Dhruva OS's
  version instead drives this from a real RTOS task).
- **A consumer with no scheduler** (like this package's own tests) can call it in a tight
  loop immediately after `dharafs_init()` returns, as shown above — this reproduces the
  *old*, always-blocking-but-complete behavior with zero regression.

Until the scan completes, `dharafs_write_raw_checked`/`_delete_raw_checked`/
`_rename_raw_checked`/`_chmod_checked`/`_chown_checked`/`dharafs_tx_begin_raw` all refuse with
a new status, **`-3`** ("recovery in progress") — never silently skipped. The
low-level `dharafs_append_raw` (used for logs) refuses too, with its ordinary
failure status `1` (since 0.2.x, 2026-12-22: before, an append during the scan
could land and then be lost when the scan's checkpoint was written) -- so
check its result as `!= 0`, not `< 0`. A read of a path
the scan hasn't reached yet also returns "not found" during this window — an honestly *wrong*
answer for that specific path, not a slow-but-eventually-correct one, exactly like any other
dirindex miss.

### On-disk block layout: chosen by the consumer

Where each region lives is the consumer's decision (2026-12-04), the way a Zephyr board
defines flash partitions or Linux an MTD partition table: you implement
`dharafs_layout_base(rgn) -> i64` (see "What you must provide"), and DharaFS sizes each
region from its own formats and the log size. `dharafs_init` checks the layout first
(`dharafs_layout_validate`) and refuses to mount (returns `-100 - code`, touching no block)
if a region overlaps the log or another region, or if the log is larger than the bad-block
bitmap covers.

| Region id (`src/layout.vani`) | Size | Pool width |
|---|---|---|
| `DHARAFS_REGION_LOG_END` | the log is blocks `[1, value)`; value is an exclusive end, at most 2048 | — |
| `DHARAFS_REGION_CRYPTO_META` | ceil(log end / 16) | — (Tier 2 media encryption) |
| `DHARAFS_REGION_ECC_TABLE` | ceil(log end / 16) | — (16 entries/sector) |
| `DHARAFS_REGION_WEAR_TABLE` | ceil(log end / 64) | — (64 entries/sector) |
| `DHARAFS_REGION_CHECKPOINT` | 8 | 8-way |
| `DHARAFS_REGION_WRITE_CURSOR` | 8 | 8-way |
| `DHARAFS_REGION_BADBLOCK` | 8 | 8-way |
| `DHARAFS_REGION_SUSPECT` | 8 | 8-way |
| `DHARAFS_REGION_DIRINDEX` | 25 (header + 24 data blocks) | — |

`test/host_stubs.vani` returns the package's historical layout (log 1–2047, metadata at
4000–4440 on a 4480-block virtual disk), which is a reasonable starting point for any
device with room below block 4480.

ECC parity entries are two-slot ("DEC2", 2026-12-04): the new parity and the one it
replaces, persisted before the data write, so a power cut between the two writes can never
make intact data read as uncorrectable. Older one-slot ("DECC") entries are still read.

## Garbage collection (0.2.0)

Ported from DhruvaOS on 2026-12-13 (`src/gc.vani`, design in
[docs/GC.md](docs/GC.md)): compaction runs as resumable bounded steps (one
log block per `dharafs_compact()` call, then an erase phase), starts a pass
only when exact dead-block accounting says it pays (>= 32 dead and >= 1/8 of
what is used, or free space low), keeps 16 blocks for deletions, bounds the
writer's own reclaim work, rotates logs through a fixed ring of names, and
retires tombstones crash-safely once a completed pass has carried them (the
last completed pass id lives in a checkpoint extension). `dharafs_compact_full`
runs one whole pass on request.

**Breaking change from 0.1.x:** `dharafs_compact()` is one bounded step, not
a whole pass; and writes are refused until the boot recovery scan completes
(0.1.x let a single-block append write past the log end meanwhile).

## What this package does NOT include, on purpose

- **Any bespoke crypto beyond ChaCha20-Poly1305/SHA-256/HMAC/PBKDF2** — no AES, no TLS. Those
  four primitives (`src/crypto.vani`) are what media encryption and verified I/O are actually
  built on; anything beyond that is a separate, independent add-on this package doesn't need.

## Tier 2: media encryption and verified I/O

**Media encryption** (`src/media_crypto.vani`, real ChaCha20-Poly1305 AEAD, ported from
Dhruva OS's own round-69 implementation) is hooked in at `dharafs_block_read`/
`dharafs_block_write` -- the one choke point every physical block read/write already passes
through -- so every higher FS layer (checksums, journaling, permissions, dirindex,
snapshots) keeps operating on plaintext; only the bytes that actually reach
`dharafs_backend_read_block`/`_write_block` are ciphertext. Off by default. Real tamper
detection (a corrupted on-disk block or tag is rejected, not silently decrypted into
garbage) and no two-time-pad weakness (a per-block write-counter, persisted alongside the
tag, guarantees the same block written twice never reuses a keystream).

```
let init_status: i64 = dharafs_init();
let key_status: i64 = dharafs_crypto_key_init("your passphrase here", "a salt", 20000);
let _ = dharafs_crypto_set_enabled(1 as u32);
// every dharafs_append/read/dharafs_block_write/read call is now encrypted at rest
```

`dharafs_crypto_key_init(passphrase, salt, iterations)` derives the key via
PBKDF2-HMAC-SHA256 -- unlike Dhruva OS's own kernel (which hardcodes one fixed
passphrase/salt, an honest limitation of a project with no hardware key store), this
package leaves that choice to you: where the passphrase comes from is your call.
`encrypt_block`/`decrypt_block` both fail closed (return `-2`) if you enable encryption
without ever calling `dharafs_crypto_key_init` first, rather than silently encrypting with
an all-zero key.

**Verified I/O** (`src/verified_io.vani`, ported from Dhruva OS's own round-48
implementation) adds `dharafs_write_verified`/`dharafs_read_verified`: a SHA-256 digest of
the file's data is written alongside it (at `path + ".sha256"`, no on-disk record format
change), and re-checked on every verified read. `dharafs_read_verified` returns `-3` if the
data doesn't match its digest -- tamper or corruption beyond what the per-record checksum
alone catches. Composes with media encryption with no special handling needed: the digest
covers plaintext, exactly like every other core.vani function already sees plaintext
regardless of whether encryption is on.

## Tier 3: the priority-aware FS request queue

Every `dharafs_*` call runs synchronously, inline, in whatever task called it -- there's no
way for a higher-priority task's write to jump ahead of a lower-priority one's. `src/fsqueue.vani`
(ported from Dhruva OS's own implementation) adds an opt-in, bounded (8-slot) queue on top:

```
let slot: i64 = dharafs_queue_submit("log.txt", "some data");  // enqueues, doesn't write yet
let result: i64 = dharafs_queue_dispatch_one();  // processes the single highest-priority pending request
```

`dharafs_queue_dispatch_one` picks the numerically lowest priority value (this project's "0 is
highest" convention), oldest submission breaking ties (FIFO fairness, not an arbitrary tie
order), and runs it through the exact same `dharafs_append_raw`/`dharafs_delete_raw` every
synchronous call already uses -- same crash-consistency guarantees, same dirindex
integration. Draining the queue (calling `dispatch_one` repeatedly until it returns `-1`)
from a dedicated background task is entirely your own responsibility -- this package has no
scheduler to run one on.

This is the one feature with a genuine, unavoidable dependency on your kernel's scheduler:
`dharafs_queue_submit` (the convenience wrapper above) tags each request with the calling
task's own `current_eff_prio()`/`current_task_get()`. There's no portable default for "what
is this task's priority" the way there was for encryption (which could default to off) --
but if you don't have a real multi-priority scheduler, stubbing both to a fixed value (see
`test/host_stubs_scheduler_stub.vani`) is a fine, honest degradation: the queue still works
correctly, every request just ties on priority and falls back to pure FIFO order. Every
*other* function in `fsqueue.vani` (`dharafs_queue_submit_write_raw`/`_submit_delete_raw`
take priority/task_id as explicit parameters) has zero scheduler dependency at all.

`dharafs_queue_dispatch_one` calls `dharafs_append_raw`/`_delete_raw` directly, not the
verified-I/O variants -- a queue-dispatched write does not get a verified-I/O digest. This
is a real, by-design boundary matching Dhruva OS's own upstream interface exactly, not a gap
introduced by this extraction.

### Choosing an entry point

```
use "dharafs/src/lib_tier3.vani";     // everything: encryption + verified I/O + the queue
use "dharafs/src/lib_tier2.vani";     // encryption + verified I/O, no queue
use "dharafs/src/lib_encrypted.vani"; // media encryption only
use "dharafs/src/lib_verified.vani";  // verified I/O only
use "dharafs/src/lib_queued.vani";    // the FS request queue only
```

## What you must provide

DharaFS is vani end to end (2026-12-01): the runtime state it needs -- scratch buffers, the
directory index, snapshot/queue tables, the hardening-round state -- ships with the library
as `runtime/*.vani`, and every entry point `use`s the runtime files it needs. You link no C.

What stays yours are the *seams* to your environment, below. vani resolves names globally,
so a vani consumer simply **defines** these functions anywhere in the program (no
declaration needed in the library). A consumer that implements them in C instead adds
`use "src/seams_extern.vani";`, which declares them all `extern "C"` -- don't `use` it if
you define them in vani (an extern plus a definition of one name is a duplicate).

Always (block I/O, allocator, logging, clock):

| Function | Purpose |
|---|---|
| `dharafs_backend_read_block(block_num, buf) -> i64` | Read one 512-byte block. 0 = success. |
| `dharafs_backend_write_block(block_num, buf) -> i64` | Write one 512-byte block. 0 = success. |
| `dharafs_backend_read_block_once(block_num, buf) -> i64` | Read one 512-byte block, deliberately with NO retry ladder (used only by the hardening round's own N-way-pool bootstrap lookups, each of which already tolerates any one slot failing outright). If your backend has no retry logic of its own, this can simply call `dharafs_backend_read_block`. |
| `dharafs_backend_now_us() -> u32` | A monotonic microsecond clock, for `dharafs_recovery_scan_continue`'s own per-call time budget. `test/host_stubs.vani` uses the C library's `clock()`; a real embedded consumer would use its own free-running hardware timer. |
| `dharafs_alloc_bytes(n) -> mut ref i64` | Allocate `n` zeroed bytes. Never freed — this is a bump allocator by design (see `test/host_stubs.vani` for a static-arena example). |
| `dharafs_log_puts(s: Str) -> i64` | Write a string to your log sink. |
| `dharafs_log_putc(c: i64) -> i64` | Write one character to your log sink. |
| `dharafs_log_put_hex32(v: u32) -> i64` | Write a `u32` as 8 hex digits to your log sink. |
| `dharafs_layout_base(rgn: i64) -> i64` | Where region `rgn` starts on your medium (`DHARAFS_REGION_*` in `src/layout.vani`; for `DHARAFS_REGION_LOG_END`, the log's exclusive end). See "On-disk block layout". |

`src/lib.vani` / `src/lib_verified.vani` / `src/lib_queued.vani` only (the other three
entry points implement media encryption for real). Either `use
"runtime/dharafs_crypto_off.vani"` (encryption off, blocks pass through) or define these
five yourself:

| Function | Purpose |
|---|---|
| `dharafs_crypto_get_enabled() -> u32` | Return `1` to enable the media-encryption hook, `0` to disable it. |
| `dharafs_crypto_ever_get() -> u32` | Whether encryption has ever been used on this volume (reads then consult per-block state). |
| `dharafs_crypto_mark_plaintext(block_num) -> i64` | Record that a block was written unencrypted. |
| `dharafs_crypto_encrypt_block(block_num, plaintext, out_ciphertext) -> i64` | Encrypt one block before it's written. Only called if the hook above is enabled. |
| `dharafs_crypto_decrypt_block(block_num, ciphertext, out_plaintext) -> i64` | Decrypt one block after it's read. Only called if the hook above is enabled. |

`src/lib_queued.vani` / `src/lib_tier3.vani` only (see
`test/host_stubs_scheduler_stub.vani` for a fixed-value stub if you have no real per-task
priority concept):

| Function | Purpose |
|---|---|
| `current_eff_prio() -> u32` | The calling task's own effective scheduling priority (0 = highest). Only called from `dharafs_queue_submit`. |
| `current_task_get() -> u32` | The calling task's own ID. Only called from `dharafs_queue_submit`. |

### Runtime files by entry point

Each entry point already `use`s these; listed so you know what is in your program:

| Entry point | Runtime (`runtime/*.vani`) |
|---|---|
| `src/lib.vani` | `dharafs_runtime`, `dharafs_hardening_runtime` |
| `src/lib_encrypted.vani` | `dharafs_runtime`, `dharafs_hardening_runtime`, `dharafs_crypto_runtime`, `dharafs_media_crypto_runtime` |
| `src/lib_verified.vani` | `dharafs_runtime`, `dharafs_hardening_runtime`, `dharafs_crypto_runtime`, `dharafs_verified_io_runtime` |
| `src/lib_queued.vani` | `dharafs_runtime`, `dharafs_hardening_runtime`, `dharafs_fsqueue_runtime` |
| `src/lib_tier2.vani` | `dharafs_runtime`, `dharafs_hardening_runtime`, `dharafs_crypto_runtime`, `dharafs_media_crypto_runtime`, `dharafs_verified_io_runtime` |
| `src/lib_tier3.vani` | all six |

The runtime keeps its state in `static` storage and reaches buffers through the
`ref_addr` / `addr_ref` builtins (vani-compiler, 2026-12-01).

Also needs a real build-time dependency on [`vani-crc`](https://github.com/enthusiasticgeek/vani-crc)
(`[deps]`, see `vani.toml`) and a direct relative `use` of
[`vani-galois`](https://github.com/enthusiasticgeek/vani-galois)'s `src/lib.vani` (not a
`[deps]` entry -- see `vani.toml`'s own comment for why) -- both must sit as sibling
directories (`../vani-crc`, `../vani-galois`) next to this package's own checkout.

`test/host_stubs.vani` (block I/O on an in-memory disk, allocator, log, clock),
`runtime/dharafs_crypto_off.vani` and `test/host_stubs_scheduler_stub.vani` are complete,
working examples of each seam group.

## Testing

Each test file `use`s its stubs; nothing is linked in:

```sh
vanic run test/host_test.vani --backend=c             # Tier 1 round trip
vanic run test/host_test_hardening.vani --backend=c   # ECC, N-way pools, bad blocks, 3-tier boot
vanic run test/host_test_tier2.vani --backend=c       # media encryption + verified I/O
vanic run test/host_test_fsqueue.vani --backend=c     # the FS request queue
vanic run test/host_test_tier3.vani --backend=c       # all three additions together
vanic run test/host_test_gc.vani --backend=c          # compaction gate, accounting, tombstone retirement
sh test/run_examples.sh                               # the tutorial examples, both backends, against expected output
```

`test/host_test.vani` runs a real standalone round trip (init, append, read, overwrite,
rename, delete) against an in-memory disk. `test/host_test_tier2.vani` additionally runs:
SHA-256/HMAC-SHA256/PBKDF2-HMAC-SHA256 known-answer tests (verified against Python's
`hashlib`/`hmac`) and a ChaCha20-Poly1305 AEAD known-answer test (verified against the real
`cryptography` library) with tag- and ciphertext-tamper rejection checks; a real media
encryption round trip including the two-time-pad fix and tamper detection; a full
`dharafs_block_write`/`dharafs_read` integration test proving on-disk bytes are real
ciphertext while the higher-level API stays transparent; a verified-I/O round trip with tamper
detection; and a combined media-encryption + verified-I/O composition test. `test/host_test_fsqueue.vani`
covers priority ordering with FIFO tie-breaking (four requests submitted out of priority
order, dispatched one at a time, each checked against the live filesystem to confirm the
exact dispatch order), full-queue rejection, oversized-path/data/negative-length rejection,
delete-via-queue, and the one scheduler-dependent function (`dharafs_queue_submit`) against a
fixed stub. `test/host_test_tier3.vani` confirms all three additions link and run together
with zero conflict, including one real cross-feature check: a write dispatched through the
queue is transparently encrypted at rest, exactly like a direct `dharafs_append` call.

`test/host_test_hardening.vani` covers: real BCH ECC correction (an injected single-bit
error on the backing store, corrected transparently on read); the N-way checkpoint and
write-cursor pools' own generation tiebreak; two-tier bad-block classification (a first
failure only suspects, a second confirms, a success in between forgives); the full
three-tier boot path end to end (a fresh device arms and completes the background Tier 3
scan, a real compaction pass writes its own checkpoint, a simulated reboot against the same
backing store engages Tier 2's cursor fast path, and a simulated clean shutdown engages Tier
1's scan-skipped-entirely fast path); and write-path gating (every write-shaped call refused
with `-3` while recovery is active, succeeding immediately once it completes).

All five suites have zero dependency on any Dhruva OS kernel code, and all five have been
verified clean under AddressSanitizer/UndefinedBehaviorSanitizer (the only sanitizer findings
were expected one-time startup allocations from the bump allocator, not leaks in a repeated
code path; that run predates the 2026-12-01 move to a pure-vani runtime and test stubs).

### Static scratch-buffer bounds audit

```sh
python3 test/scratch_bounds_audit.py
```

`buf_read_byte`/`buf_write_byte`/`buf_read_u32`/`buf_write_u32`/`buf_checksum`
(`src/buf_primitives.vani`) give vani code entirely unchecked raw pointer+offset access into
the fixed-size scratch buffers `runtime/*.vani` declares as `static` storage — by design,
matching the semantics of the upstream assembly this logic was ported from. `test/scratch_bounds_audit.py` statically catches the resulting bug class:
a vani-side offset expression that can exceed a buffer's real C-side capacity, silently
corrupting whatever static data sits next in memory. It flags (1) a literal offset that
unconditionally overruns a buffer, and (2) an offset derived from a `while VAR < BOUND`
loop's own induction variable that overruns at the loop's maximum reachable value.

Buffer identity is resolved in two tiers: DIRECT (the call site passes a buffer accessor,
e.g. `sha256_h_scratch_get()`, straight in as the first argument — severity DEFINITE for
check 1, REVIEW for check 2) and INTERPROCEDURAL (the first argument is a local variable or
function parameter instead — the tool traces it backward through `let` bindings and,
recursively, through every call site of the enclosing function, unioning results into a set
of candidate buffers when a helper is genuinely called with more than one; always REVIEW,
since the buffer identity itself is inferred rather than observed). Together the two tiers
resolve 399 of 486 real call sites (82%); the remaining 87 are values from a
consumer-provided allocator (`dharafs_alloc_bytes`) or other patterns outside what the
tracer attempts — a documented, open gap, not silently claimed as covered. Pass
`--log-level=DEBUG` to see the full resolution chain (call sites visited, locals traced,
recursion-guard hits, unresolved leaves) for every call site — useful for checking why a
particular one did or didn't resolve. Current state: 0 DEFINITE, 0 REVIEW.

## Documentation

| Document | Contents |
|---|---|
| [tutorials/](tutorials/README.md) | Step-by-step tutorials, beginner to advanced, with runnable examples and an FAQ — [read online](https://enthusiasticgeek.github.io/dharafs/) or `mdbook serve` in `tutorials/` |
| [docs/USER_MANUAL.md](docs/USER_MANUAL.md) | On-disk format, permissions, crash consistency, full API |
| [docs/GC.md](docs/GC.md) | Garbage collection |
| [CONTRIBUTING.md](CONTRIBUTING.md) | How to contribute |

## License

Apache License 2.0 — see `LICENSE` and `NOTICE`.
