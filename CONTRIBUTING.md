# Contributing to DharaFS

Thanks for your interest. DharaFS stores data that must survive power loss,
so correctness comes before speed or features.

## Ground rules

1. **All code in vāṇी.** No C. The package must stay kernel-agnostic: it
   reaches the outside world only through the seams in `README.md` ("What you
   must provide"): block I/O, an allocator, a logging sink and the optional
   crypto hooks.
2. **Crash consistency first.** Every change to the write path has to leave
   the filesystem recoverable if power is cut at any point. Explain in the
   commit message why the new ordering is safe.
3. **Root causes, not workarounds.** Don't hide a failure with retries or
   delays. Find out why it happens and fix that.
4. **Bounded work.** No unbounded loops; long work (recovery scan, GC) runs
   in bounded steps the caller can schedule. Fixed-size buffers allocated
   once, never per call.
5. **On-disk format changes** need a version bump, a migration story, and an
   update to `docs/USER_MANUAL.md`.
6. **Reuse kosh packages** (CRC, Galois fields, AEAD) instead of
   reimplementing them here.

## Before you send a change

Run all six host suites:

```sh
vanic run test/host_test.vani --backend=c
vanic run test/host_test_hardening.vani --backend=c
vanic run test/host_test_tier2.vani --backend=c
vanic run test/host_test_fsqueue.vani --backend=c
vanic run test/host_test_tier3.vani --backend=c
vanic run test/host_test_gc.vani --backend=c
```

and the static scratch-buffer audit (`test/scratch_bounds_audit.py`, see
`README.md`), which must stay at 0 DEFINITE, 0 REVIEW.

Add a test for every bug fix that fails before the fix and passes after it.

DharaFS is also used by [DhruvaOS](https://github.com/enthusiasticgeek/dhruvaos),
which vendors this package and runs it on real SD cards with power-loss
tests. Changes that affect behaviour should be checked there too.

## Commits

- One logical change per commit, with a message that says what changed and
  why.
- Update `README.md` and `docs/USER_MANUAL.md` in the same commit when the
  API or behaviour changes.

## Reporting bugs

Open an issue with a minimal sequence of calls that reproduces it (ideally a
host test), the expected and actual results, and the package version. Report
data-loss or security problems to the maintainer privately first.

## License

By contributing you agree your work is licensed under the Apache License 2.0
(see `LICENSE`).
