# Porting: the seams to your hardware

DharaFS has no idea what hardware it runs on. You give it a few functions
(*seams*); vāṇī resolves names globally, so you just define them anywhere
in your program. `test/host_stubs.vani` is a complete example on an
in-memory disk.

## Always needed

| Function | Does |
|---|---|
| `dharafs_backend_read_block(block, buf) -> i64` | read one 512-byte block; 0 = ok |
| `dharafs_backend_write_block(block, buf) -> i64` | write one block; 0 = ok |
| `dharafs_backend_read_block_once(block, buf) -> i64` | read with no retries (or just call the one above) |
| `dharafs_backend_now_us() -> u32` | a free-running microsecond clock |
| `dharafs_alloc_bytes(n) -> mut ref i64` | n zeroed bytes, never freed (a bump allocator is fine) |
| `dharafs_log_puts(s)`, `dharafs_log_putc(c)`, `dharafs_log_put_hex32(v)` | where messages go |
| `dharafs_layout_base(region) -> i64` | where each region lives on your medium |

## The layout

You decide where DharaFS's regions sit, like a flash partition table:

```vani
fn dharafs_layout_base(rgn: i64) -> i64 {
  if rgn == DHARAFS_REGION_LOG_END { return 2048; }        // log = blocks [1, 2048)
  if rgn == DHARAFS_REGION_CRYPTO_META { return 4000; }
  ...
}
```

`dharafs_init` validates the layout first and refuses to mount — touching
nothing — if regions overlap or the log is too large (it returns
`-100 - code`). Keep the regions clear of anything else on the medium (a
boot partition, other data).

## Writing a block driver

- Return non-zero on any error; DharaFS retries, then treats a block that
  fails twice as bad and avoids it.
- A write must be durable when it returns 0 (wait for the card's busy
  state to end).
- Do not cache writes unless the cache is flushed in order: DharaFS's crash
  safety assumes blocks reach the medium in the order it writes them.

## Encryption and scheduler seams

Depending on the entry point you also provide (or `use` the off-switch for)
the media-encryption hooks, and for the request queue the caller's priority
and task id. See [Entry points](02_entry_points.md).

Next: [entry points](02_entry_points.md).
