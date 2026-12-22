# What DharaFS is for

DharaFS keeps the **small data a device must never lose** on media that
can lose power at any moment. Every write is either completely there after
a power cut or not there at all, boot recovery takes a bounded time, and
the code needs no heap, no threads and no operating system beyond reading
and writing 512-byte blocks.

## Good fits

**Device configuration.** Network settings, calibration values, user
preferences. Rewrite a file whole with `dharafs_append` (the newest version
wins); a power cut mid-write leaves the previous settings intact instead of
a half-written file that bricks the next boot.

**Sensor and event logs.** `dharafs_log_append("temp", "21.5;")` keeps a
rolling log in bounded space: numbered files of about 3.5 KB, only the
newest generations kept, so a logger that runs for years never fills the
card. See [Rolling logs and snapshots](intermediate/01_logs_snapshots.md).

**Keys and secrets.** Owners, permissions and (with the encryption entry
point) ChaCha20-Poly1305 at rest under a key you supply: SSH host keys, TLS
certificates, WiFi passphrases. See
[Owners, permissions and attributes](intermediate/02_permissions.md) and
[Entry points](advanced/02_entry_points.md).

**Crash records and black boxes.** After a fault, the last state is written
in one atomic record and is still there after the watchdog reset.

**Update bookkeeping.** Which firmware slot is active, how many boot
attempts are left, the last good version: tiny records that must be
correct after any power cut.

**Consistent views for readers.** A snapshot pins a point in time, so a
reader (a report, an upload) sees one consistent set of files while writers
carry on. See [Rolling logs and snapshots](intermediate/01_logs_snapshots.md).

## Where it runs

- **[DhruvaOS](https://github.com/enthusiasticgeek/dhruvaos)** on the
  Raspberry Pi 1 B: configuration, users and keys, logs, crash records, and
  the catalog of its large-file store.
- **Another RTOS or bare metal:** implement the block read/write seams for
  your SD card or flash layer. See [Porting](advanced/01_porting.md).
- **Host programs and tests:** an in-memory disk; every example in this
  book runs on a PC.

## Poor fits

- **Media and large files.** A file holds a few KB and the whole log region
  is about a megabyte, on purpose, so boot recovery stays bounded. Keep big
  files elsewhere (DhruvaOS puts them in a separate bulk partition and keeps
  only their catalog in DharaFS).
- **Databases with random updates inside big files.** Every change writes a
  new version of the record; there is no in-place update.
- **Directories and POSIX semantics.** A path is a flat name of up to 32
  bytes (`/` is just a character, not a directory); there is no
  `open`/`seek` API and no hard links.

Next: [How DharaFS works, in five minutes](beginner/01_concepts.md).
