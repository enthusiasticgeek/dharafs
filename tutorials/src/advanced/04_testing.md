# Testing

The package's suites run on your PC against an in-memory disk:

```sh
vanic run test/host_test.vani --backend=c             # round trip
vanic run test/host_test_hardening.vani --backend=c   # ECC, pools, bad blocks, boot tiers
vanic run test/host_test_tier2.vani --backend=c       # encryption + verified I/O (+ known-answer crypto tests)
vanic run test/host_test_fsqueue.vani --backend=c     # the request queue
vanic run test/host_test_tier3.vani --backend=c       # everything together
vanic run test/host_test_gc.vani --backend=c          # compaction policy and accounting
python3 test/scratch_bounds_audit.py                  # every fixed buffer access has a bound
```

The test stubs can inject faults (`host_fail_read_block`) to exercise the
error paths.

## Static guarantees

Most functions carry `#[bounded_stack(bytes = N)]`: the compiler computes
the worst-case stack through every call chain and fails the build if it
exceeds `N`. When you change a function on a deep path you will see which
bound it breaks and through which chain — fix the cost, or raise the bound
with a comment saying why.

## On a device

The crash-safety claim is tested by cutting power: DhruvaOS's
`test/power_yank.py` kills its emulator in the middle of writes again and
again and checks that every file is either its old or its new version.
Do the same with your port before trusting it.
