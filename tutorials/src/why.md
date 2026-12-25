# Why DharaFS, and when not to use it

## Bottom line

**DharaFS keeps the small things a device must never lose (settings, keys,
logs, crash records, small data files) intact through any power cut, on a
plain SD card, with bounded time per call.** It is not for large files and
not for sharing a card with a PC.

| Use DharaFS for | Use something else for |
|---|---|
| configuration, WiFi credentials, device keys (optionally encrypted) | video, audio, photos, datasets: tens of MB and more |
| event, audit and crash logs that must survive the crash | a card you also want to open on a PC |
| boot counters and update state (A/B slots, rollback) | a Linux root file system |
| small data files and records, up to a few KB each (20 KB in DhruvaOS) | a database with millions of rows |
| devices with no OS, or a small RTOS, and real-time tasks that must not stall | raw NAND chips with no block layer (use UBIFS or YAFFS2 there) |

## The name

**धारा** (*dhārā*) is Sanskrit for a stream, a flow, a steady current. In
Devanagari it is four signs: **ध** (*dha*) + **ा** (long *ā*) + **र**
(*ra*) + **ा** (long *ā*).

A log-structured file system is exactly that: one stream of records that
only ever flows forward. A change is a new record at the end; nothing
already written is changed in place, so there is nothing half-changed for a
power cut to leave behind.

Its near-twin **धरा** (*dharā*, with a short first *a*) means the earth,
"the one who holds", from the root **धृ** (*dhṛ*): to hold, to bear, to
support. That is the other half of the job.

The operating system it was written for is
[DhruvaOS](https://github.com/enthusiasticgeek/dhruvaos): **ध्रुव**
(*dhruva*), the pole star, fixed and dependable. The OS is the fixed
point; the file system is the steady stream that holds its data.

## Why another file system?

Because none of the usual ones gives all of this at once on a cheap SD
card: crash safety, bounded time per call, ECC against bit rot,
permissions and authenticated encryption, in a small library that needs no
OS and whose memory safety and stack use the compiler checks.

| | FAT32 / exFAT (vfat, FatFs) | ext4 | UBIFS, JFFS2 | LittleFS | **DharaFS** |
|---|---|---|---|---|---|
| Power cut during a write | can damage the allocation table or a directory; `fsck` / `chkdsk` repairs | journal replay (metadata; file data depends on the mount mode) | designed to survive it | designed to survive it (copy-on-write) | survives it: append-only records, each checksummed; old or new version, never half |
| Medium | block devices (SD, USB, disk) | block devices | **raw** NAND / NOR flash (Linux MTD), not SD cards | NOR flash, block devices | 512-byte block devices, built around SD card failure modes |
| Needs | any OS, or the FatFs library | Linux (or the lwext4 library) | Linux | a small C library, no OS | a small vāṇī library, no OS |
| Time to come up after a crash | `fsck` grows with the card | journal replay; a full `fsck` after errors grows with the size | JFFS2 scans the whole chip; UBIFS is fast | short, bounded | clean shutdown: no scan at all; crash: a short scan from a saved cursor; worst case a background scan while the system runs |
| Bit errors | left to the card | metadata checksums | ECC by the NAND driver | left to the medium | BCH ECC corrects 8 bits per block, plus a checksum per record and bad-block tracking |
| Permissions | none | Unix | Unix | none | owner, group, mode per file |
| Encryption at rest | no | fscrypt | fscrypt (UBIFS) | add your own | ChaCha20-Poly1305 per block, tamper-evident (optional) |
| Large files | FAT32 up to 4 GB, exFAT huge | huge | large | large | **no**: 4 KB per file here, 20 KB in DhruvaOS |
| Readable on a PC | everywhere | Linux | no | no | no |
| Checked by the compiler | C | C | C | C | vāṇī: bounds checks, stack-depth limits, timing budgets |

LittleFS is the closest relative and is far more widely used. Choose it if
you work in C and need none of the extras. DharaFS adds per-file
permissions, snapshots, authenticated encryption, BCH ECC with bad-block
tracking and a recovery scan that never blocks boot, and every function
carries compiler-checked stack and time bounds.

## Can I use it with ext4, FAT32, UBIFS ...?

DharaFS does not sit inside or on top of another file system. It owns a
range of blocks you give it (see [porting](advanced/01_porting.md)), and
other file systems can live in **other** partitions or regions of the same
medium, if your system has drivers for them.

| Combination | Works? |
|---|---|
| DharaFS region + FAT32 / exFAT partition on one SD card | yes: keep the small critical files in DharaFS, bulk data in the FAT partition (your device needs a FAT driver; FatFs is the usual one) |
| DharaFS region + ext4 partition | yes on Linux: ext4 by the kernel, DharaFS in your program over the raw partition (as in the host tests) |
| DharaFS **inside** a file on ext4 or FAT | not designed for it: DharaFS expects real blocks and does its own crash safety; on top of another file system's caching the guarantees no longer hold |
| DharaFS on raw NAND next to UBIFS | not directly: DharaFS needs 512-byte block reads and writes, so a block layer (an FTL) has to come first; untested |
| On DhruvaOS | the kernel reads only DharaFS and its own bulk store; the card's FAT32 partition is the Pi's boot partition, read by the firmware; there is no ext4, exFAT or UBIFS driver |

## What goes where on DhruvaOS: file, stream or bulk store

This package's limit is 4 KB per file. DhruvaOS's copy of DharaFS raises
it to 20 KB and adds two ways past it:

| Size | Where | How it is kept | Example |
|---|---|---|---|
| up to 20 KB | an ordinary DharaFS file | written in one piece; replaced atomically | `/config/ntp`, a key, a 2 KB settings file |
| 20 KB to about 1.5 MB | a **stream** in DharaFS (`stream write`, `scp` to a normal path) | 4 KB segment files behind a small manifest; the manifest is written last, so a replaced stream is old or new, never mixed. The whole DharaFS area is 3.3 MB, and a replacement needs room for both versions | a log export, a small firmware blob, a 600 KB WAV |
| MBs to 2 TiB | the **bulk store** (`/bulk/<name>`) | not DharaFS: its own partition on the same card, written once in 32 KB units with a CRC per block; the list of files is kept in DharaFS, so adding a file is one atomic DharaFS write | a 200 MB recording, a music library, a dataset |

Rule of thumb: settings and records in files; anything you would attach to
an email in a stream; anything you would put on a USB stick in the bulk
store.

## Video and audio files (.mp4, .mkv, .wav, .mp3, ...)

DharaFS does not care what bytes a file holds, only how many. Media files
are simply too big for it:

| File | Typical size | In DharaFS? |
|---|---|---|
| a 2 s notification sound, 8 kHz mono WAV | 32 KB | no as one file (over 20 KB); yes as a DhruvaOS stream |
| a 30 s song clip, 44.1 kHz stereo WAV | 5 MB | no: bigger than the whole file system |
| a 4-minute song, MP3 at 192 kbit/s | 6 MB | no |
| 1 minute of 1080p video, H.264 in .mp4 | 50 to 100 MB | no |
| 1 minute of 1080p video, H.265 in .mp4 / .mkv | 25 to 60 MB | no |

The codec (H.264, H.265, AAC, MP3, FLAC) makes no difference to the file
system: compressed or not, these files are megabytes to gigabytes, and
DharaFS stops at a few MB in total.

**Workarounds:**

1. **A separate store for the big files, an index in DharaFS.** Put the
   media in its own partition (FAT32 or exFAT if a PC must read the card,
   or a raw write-once area like DhruvaOS's bulk store) and keep in DharaFS
   what must survive a crash: the list of files, their sizes and checksums,
   the playback position, settings. Committing a new file is then one
   atomic DharaFS write.
2. **On DhruvaOS: the bulk store** (`/bulk/`) takes any file type, byte for
   byte, up to 2 TiB: `scp -O movie.mp4 root@board:/bulk/movie.mp4`. A power
   cut never leaves a half-written file there, and every block is
   CRC-checked on reading.
3. **Small clips** (up to about 1.5 MB) fit a DhruvaOS stream, inside
   DharaFS's crash safety.

Storing is not playing. DhruvaOS's `audio play` plays **uncompressed PCM
WAV** (8 or 16 bits, mono or stereo, 8 to 48 kHz) from the bulk store or a
stream. It has no MP3, AAC, H.264 or H.265 decoder. Convert on a PC first,
for example `ffmpeg -i song.mp3 -ac 2 -ar 44100 -c:a pcm_s16le song.wav`.
Over Bluetooth the phone decodes and the board receives SBC audio. Video
can be stored and copied, not shown.

## Examples

- **A thermostat** keeps its schedule (`/config/schedule`, 1 KB), the WiFi
  password (encrypted) and a rolling temperature log
  (`dharafs_log_append`, rotated over a fixed number of files). A power cut in the middle of
  saving a new schedule leaves the old one.
- **A door controller** keeps the list of badge IDs, readable only by its
  service user (mode 0600), and an audit log of every opening that an
  attacker who pulls the card cannot quietly edit (verified I/O, encryption).
- **A data logger** writes one record a second for months. Writes are
  sequential, metadata rotates over 8 blocks, and compaction only runs when
  it frees real space, so the card is not worn out in one spot.
- **An updater** keeps "which slot is active, how many boot attempts"
  in DharaFS, so a power cut in the middle of an update never leaves the
  device unsure which kernel to boot.

## When not to use DharaFS

- **Large data.** The whole file system is small on purpose (about
  900 KB here, 3.3 MB in DhruvaOS) so that boot recovery stays bounded.
  Put media and datasets elsewhere.
- **The card must be readable on a PC.** No PC can mount DharaFS. Use
  FAT32 / exFAT for exchange.
- **You need a general-purpose POSIX file system** (real directories,
  hard links, `mmap`, many writers at once). DharaFS has prefix paths, one
  writer at a time (or its priority queue), whole-file reads and writes.
- **You need the most proven option.** DharaFS is young, developed and
  tested within one project (real-hardware SD cards, power-cut sweeps, QEMU
  tests), not in millions of devices. LittleFS, FatFs or ext4 have that
  record.
- **Your code is not vāṇī.** DharaFS is a vāṇī library. C programs can call
  it only through the vāṇī toolchain.
- **Raw NAND flash** without a block layer: use UBIFS, YAFFS2 or an FTL.
