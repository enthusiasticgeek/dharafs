# Hardening: ECC, bad blocks, metadata pools

These are always on, in every entry point. They came from DhruvaOS's
real-hardware testing, where SD cards wore out under a filesystem's own
metadata writes.

- **BCH error correction** (t = 8): every block carries parity; up to 8
  flipped bits per block are corrected on read. More than that fails the
  read — corrupted data is never returned as good.
- **Two-step bad-block marking**: a first failure only *suspects* a block
  (most SD hiccups are transient); a second, independent failure marks it
  bad, and DharaFS stops using it. A good access clears a suspicion.
- **Rotating metadata pools**: the checkpoint, write cursor, bad-block map
  and suspect table each rotate over 8 blocks, so their frequent rewrites
  do not wear out one block.
- **Wear counters** per erase unit, for a future wear-levelling policy.

Each of these falls back safely: an ECC failure becomes an ordinary
checksum failure, a doubtful fast path becomes a full scan.

Next: [testing](04_testing.md).
