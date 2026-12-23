# FAQ

### How big can a file be? How big can the filesystem be?

One file: 4 KB in this package (20 KB, plus 4 KB-segment streams, in
DhruvaOS's copy). The log region: up to 2,048 blocks of 512 bytes, about
900 KB of data, wherever your layout puts it on the medium.

### I have files of 20 MB to 300 GB. Can I use DharaFS?

Not for those files. DharaFS keeps small critical data crash-safe and
bounds its boot-time recovery by keeping the log small. Store bulk data in
a separate area of the card (raw extents or a FAT32/exFAT partition), and
keep in DharaFS what must survive a crash — configuration, keys, logs, and
if you like an index of the bulk files. DhruvaOS's bulk store is a worked
example of this pattern: data in a partition of its own, catalog in
DharaFS, one atomic DharaFS write per committed file
([docs/BULK_STORE.md](https://github.com/enthusiasticgeek/dhruvaos/blob/main/docs/BULK_STORE.md)).

### Does DharaFS come with a bulk store? Do I format it as FAT32, exFAT, NTFS or ext4?

DharaFS itself has no bulk store: it is the crash-safe log for small,
precious files, and where a device keeps large files is the device's
decision. DhruvaOS's bulk store (`/bulk/`) is DhruvaOS's own format -- not
DharaFS and not a PC file system; on a DhruvaOS board you do not format it
yourself (the flashing script creates the partition, `bulk format` on the
board formats it). For a device of your own, a raw extent area or a
FAT32/exFAT partition both work; keep the index of large files in DharaFS
so committing one is a single atomic DharaFS write.

### What happens if the power fails during a write?

The write either completed (its checksum is valid) or it did not (the
record is ignored and the previous version stays current). Renames are
atomic too. The last moments of writes may be lost; nothing is ever
half-written.

### Does it need an operating system?

No. It needs a block read/write function, an allocator, a clock and a
place to print. It runs in DhruvaOS, on bare metal, or as a host program.

### Is there a directory hierarchy?

Paths look hierarchical (`/a/b/c`) and `dharafs_list_dir` /
`dharafs_list(prefix)` list by prefix, but directories are not separate
objects: there is nothing to create or remove.

### Is it thread-safe?

Call it from one task at a time — protect it with your own mutex — or use
the request-queue entry point, which serialises requests by priority.

### Does it wear out SD cards?

It is designed not to: writes are sequential, metadata rotates over 8
blocks, and compaction starts only when it frees real space. Expect normal
card endurance for configuration-and-logs workloads.

### Why vāṇī?

DharaFS is part of the vāṇī ecosystem: the compiler's bounded-stack and
bounds checks are what make its real-time and memory-safety claims
checkable rather than promised.
