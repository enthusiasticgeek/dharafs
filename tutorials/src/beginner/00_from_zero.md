# How files survive a power cut: file systems from zero

You can pull the power plug on a device running DharaFS (for example a
DhruvaOS board) in the middle of saving a file, plug it back in, and every file is either its old version or its new
version -- never a mix, never garbage. This chapter explains how, starting
from what a storage card actually is. No programming needed.

## 1. What an SD card really is

To the computer, an SD card is a very long row of numbered boxes called
**blocks**. Each block holds exactly 512 bytes (about half a page of text).

```text
block number:   0       1       2       3       4      ...    7,700,000
              +-------+-------+-------+-------+-------+     +-------+
              |512 B  |512 B  |512 B  |512 B  |512 B  | ... |512 B  |
              +-------+-------+-------+-------+-------+     +-------+
```

The card only understands two orders: "read block N" and "write these 512
bytes into block N". It knows nothing about files, names or folders.

A **file system** is the set of rules that turns "a row of numbered boxes"
into "a file called `/config/wifi` containing my password". Those rules
decide which blocks hold what, and how to find a file again.

## 2. Why the obvious way is dangerous

The obvious rule is: give each file a fixed place, and when the file
changes, write the new bytes over the old ones.

Now imagine the power fails halfway through that overwrite:

```text
before:   [ s s i d = h o m e   p a s s = o l d 1 2 3 ]      complete, old
writing:  [ s s i d = c a f e   p a s s = o l d 1 2 3 ]      <-- power cut here
                      ^^^^^^^^ new                ^^^^^^ still old
```

The file is now half new and half old -- a WiFi name that does not match
its password. Worse, file systems keep their *own* bookkeeping (which block
belongs to which file) in blocks too, and a torn write there can lose
files that were never being changed at all.

## 3. DharaFS's idea: never overwrite, always add

**DharaFS** follows one rule: **valid data is never
written over.** Every change is a new **record** added at the end of a
**log**, like writing in a diary in pen: you never erase a line, you add a
new line below.

```text
the log:   block 10        block 11        block 12        block 13
         +---------------+---------------+---------------+---------------+
         | /config/wifi  | /logs/boot    | /config/wifi  |   (free)      |
         | version 1     | line 1        | version 2     |               |
         | seq 41        | seq 42        | seq 43        |               |
         +---------------+---------------+---------------+---------------+
```

Each record carries:

- the file's **path** (`/config/wifi`),
- a **sequence number** that only ever goes up (41, 42, 43, ...),
- the data, and
- a **checksum**: a number computed from all the other bytes, like a
  fingerprint.

To read `/config/wifi`, find all its records and take the one with the
**highest sequence number**: version 2 (seq 43). Version 1 is still there,
untouched, but out of date.

## 4. The checksum is the safety net

What if the power fails while block 12 is being written? Block 12 then
holds some new bytes and some leftovers. When the file system reads it, it
recomputes the fingerprint from the bytes it finds -- and it does not match
the checksum stored in the record. The record is **not believed**:

```text
         block 10                  block 12
         /config/wifi v1  OK       /config/wifi v2  CHECKSUM WRONG -> ignored
                ^
                the newest record that is VALID: this is the file
```

So the file is simply still version 1. Nothing that was valid was touched,
and nothing half-written is ever trusted. That is the whole crash-safety
argument, and it needs no special hardware.

## 5. Deleting and renaming

You cannot "erase" in a pen diary either. Deleting a file adds a special
record called a **tombstone** ("`/tmp/x` is gone, seq 50"). When reading,
a tombstone newer than every data record means "this file does not exist".

Renaming needs *two* records: the content under the new name, and a
tombstone for the old name. A power cut between them would leave both
names (or, written the other way round, neither). So a rename is a small
**transaction**:

```text
  [TX: next 2 blocks belong together][/new: content][/old: tombstone]
```

At boot, a transaction marker whose blocks are not all present and valid
can only be at the very end of the log (a crash stops everything after
it), and it is treated as if it never happened: the old name is still
there, intact. Either the whole rename happened or none of it did.

## 6. Finding files fast: the index

Scanning the whole log for every read would be slow. DharaFS keeps a small
table in memory -- the **directory index** -- that remembers, for each path,
which block holds its newest record:

```text
 path (hashed)      newest record in block
 /config/wifi   ->  12
 /logs/boot     ->  11
 /data/boots    ->  57
```

If the index ever has no entry, or a wrong one, nothing breaks: the file
system falls back to scanning the log, which is always correct, just
slower. A fast path with a safe fallback is a pattern you will see again.

## 7. Turning on: three ways to boot quickly

The index lives in memory, so it is lost when the power goes off. At the
next boot it must be rebuilt. DharaFS tries the fastest safe way first:

```text
   power on
      |
      v
  was the last shutdown clean?  ---- yes ---->  TIER 1: load the saved checkpoint
      |                                         and index snapshot. Ready almost at once.
      no
      |
      v
  is there a saved "write position" hint? --- yes -->  TIER 2: start from the hint and
      |                                                 scan only the few newest blocks.
      no
      |
      v
  TIER 3: start immediately, and let a background task scan the whole log.
          Until it finishes, writes politely answer "recovery in progress".
```

This is why a device should call `dharafs_shutdown()` before powering off
or rebooting (DhruvaOS's `shutdown` and `reboot` commands do): it saves a
**checkpoint**, and the next boot is Tier 1. Pulling the plug is
*safe* -- it just makes the next boot do more work.

## 8. The log fills up: garbage collection

A diary that is only ever added to runs out of pages. Old versions (like
version 1 of `/config/wifi`) and deleted files are **dead** records: still
on the card, no longer needed. **Garbage collection** (GC) copies the live
records forward to fresh space and then frees the blocks that held only
dead ones:

```text
before GC:  [wifi v1][boot][wifi v2][tmp][tomb tmp][data] ... (full)
                dead          live    dead   dead    live
after GC:   [boot][wifi v2][data][ free  free  free  free ...]
```

GC is careful in the same way as everything else: the live copy is
written and checked **before** the old block is freed, so a power cut
during GC loses nothing. It also runs in small steps in a background task,
so it never makes the system miss a deadline, and it only starts when
enough space is actually dead to be worth the work.

## 9. When the card itself gets things wrong

Flash memory is not perfect. Over years, bits can flip, and blocks that
were written very many times wear out. DharaFS adds three defences:

- **ECC (error-correcting code).** Every block carries extra "parity" bytes
  computed with a BCH code. If up to 8 bits in the block are wrong, they are
  *corrected* on read. More than 8 and the read fails loudly -- wrong data
  is never handed out as if it were right.
- **Bad-block tracking.** A block that fails once is only *suspected*
  (most failures are a passing hiccup). A second, separate failure marks it
  **bad**, and it is never used again.
- **Spreading the wear.** The small bookkeeping records that change most
  often (the checkpoint, the write position) rotate through 8 different
  blocks instead of hammering one -- two real SD cards in this project wore
  out exactly that way before this was added.

## 10. The same idea, one level up: A/B kernel slots (DhruvaOS)

The same "never overwrite what works" idea protects the operating system
itself. The card holds **two** kernel slots, A and B:

```text
  +----------------+----------------+-----------------------------+
  | kernel slot A  | kernel slot B  | DharaFS log | bulk store ...|
  | (running now)  | (new upload)   |                             |
  +----------------+----------------+-----------------------------+
```

A kernel update is written into the slot that is **not** running. The board
then tries the new one as a **trial boot**; if it does not come up and
reach the network within the trial window, the board switches back to the
old slot on its own. A bad update -- or a power cut in the middle of one --
cannot leave the board unable to start.

## 11. Big files: a separate bulk store (DhruvaOS)

DharaFS is built for small, precious data: settings, keys, logs, crash
records. Its log is kept small on purpose so that even the slowest boot
(Tier 3) scans it quickly. Large files -- recordings, music -- go into a
separate **bulk store** on the rest of the card, written in big
write-once pieces with a checksum per block, while its *catalog* (which
file is where) is a few small DharaFS files. Committing a large file is
then a single atomic DharaFS write: the catalog either has the new entry or
it does not.

That bulk store is **DhruvaOS's**, not part of the DharaFS package, and it
is neither DharaFS nor a PC file system (FAT32, ext4, NTFS): DhruvaOS's
flashing script creates its partition and the board formats it. A device
of your own built on DharaFS decides for itself where large files go.

## Try it

The [first program](02_first_program.md) writes a file twice and reads it
back; [reading, writing, renaming, deleting](03_file_api.md) covers every
call. To see the crash safety for yourself, DhruvaOS's `test/power_yank.py`
cuts the (emulated) power in the middle of writes again and again and
checks that every file is its old or its new version.

## The ideas to remember

| Idea | One sentence |
|---|---|
| Log | Changes are added, never written over. |
| Sequence number | The newest valid record wins. |
| Checksum | A half-written record is detected and ignored. |
| Tombstone | Deleting is also an added record. |
| Index | A memory shortcut with a always-correct fallback (scan). |
| Checkpoint / tiers | A clean shutdown makes the next boot instant; an unclean one is still safe. |
| Garbage collection | Copy the living forward, then free the dead -- in small, safe steps. |
| ECC, bad blocks, rotation | The card's own mistakes are corrected, avoided and spread out. |
| A/B slots | A new kernel is tried beside the old one, never over it. |

Next: [how DharaFS works, in five minutes](01_concepts.md) -- the same ideas
with the exact record format -- then [your first program](02_first_program.md).
