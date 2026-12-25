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

### What does the name mean?

धारा (*dhārā*, written ध + ा + र + ा) is Sanskrit for a stream or a steady
flow, which is what a log-structured file system is: one stream of records
that only moves forward. Its near-twin धरा (*dharā*) means the earth, "the
one who holds". See [Why DharaFS](why.md#the-name).

### Why another file system when FAT32, ext4, UBIFS, JFFS2 and LittleFS exist?

FAT32 / exFAT can be damaged by a power cut; ext4 needs Linux and a large
driver; UBIFS and JFFS2 work only on raw flash chips, not on SD cards;
LittleFS is close and far more proven, but has no permissions, encryption
or ECC built in. DharaFS combines crash safety, BCH ECC, permissions,
authenticated encryption and boot recovery that never blocks, with
compiler-checked bounds. Full table: [Why DharaFS](why.md).

### Can I use ext4, FAT32 or UBIFS together with DharaFS?

Next to it, yes: DharaFS owns a range of blocks, and other file systems can
live in other partitions of the same card if your system has drivers for
them (FAT32 / exFAT for bulk data a PC can read, ext4 on Linux). Not inside
it or under it: DharaFS does its own crash safety on real blocks. UBIFS
needs raw NAND, so it never shares an SD card. DhruvaOS itself reads only
DharaFS and its bulk store. Details: [Why DharaFS](why.md#can-i-use-it-with-ext4-fat32-ubifs-).

### Can I keep .mp4 (H.264 / H.265), .wav or .mp3 files in DharaFS?

Not as files of that size: a minute of 1080p H.264 video is 50 to 100 MB,
a 4-minute MP3 about 6 MB, and the whole of DharaFS is a few MB. The codec
does not matter, only the size. Keep media in a separate partition or
store and its index in DharaFS; on DhruvaOS that is the bulk store
(`/bulk/`, any file up to 2 TiB). Short clips up to about 1.5 MB fit a
DhruvaOS stream. DhruvaOS plays uncompressed WAV only (convert MP3 with
`ffmpeg` first) and stores but does not show video. See
[Video and audio files](why.md#video-and-audio-files-mp4-mkv-wav-mp3-).

### When should I not use DharaFS?

For large data, for a card a PC must read, when you need full POSIX
semantics or many writers at once, when you need the most field-proven
option, or when your code is not vāṇī. See [Why DharaFS](why.md#when-not-to-use-dharafs).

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
