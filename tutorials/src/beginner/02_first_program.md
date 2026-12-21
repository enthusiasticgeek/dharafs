# Your first program

## Add DharaFS to a project

```toml
# vani.toml
[deps]
dharafs = { registry = "kosh", version = "^0.1" }
```

DharaFS also needs [vani-crc](https://github.com/enthusiasticgeek/vani-crc)
and [vani-galois](https://github.com/enthusiasticgeek/vani-galois) checked
out next to it (`../vani-crc`, `../vani-galois`).

## The program

`tutorials/examples/01_hello.vani`:

```vani
use "../../src/lib.vani";
use "../../test/host_stubs.vani";               // an in-memory 512-byte-block disk
use "../../runtime/dharafs_crypto_off.vani";    // media encryption off

fn main() -> i64 {
  assert dharafs_init() == 0;
  let scratch: mut ref i64 = dharafs_alloc_bytes(512);
  while dharafs_recovery_active_get() == (1 as u32) {
    let _ = dharafs_recovery_scan_continue(scratch, dharafs_recovery_scan_budget_us());
  }

  let buf: mut ref i64 = dharafs_alloc_bytes(4096);   // dharafs_file_max_len()
  assert dharafs_append("/config/name", "sensor-7") == 0;
  assert dharafs_append("/config/rate", "10") == 0;
  let _ = print_file("/config/name", buf);

  assert dharafs_append("/config/rate", "20") == 0;   // overwrite
  let _ = print_file("/config/rate", buf);

  let _ = dharafs_list("/config");
  assert dharafs_delete("/config/rate") == 0;
  let _ = print_file("/config/rate", buf);
  return 0;
}
```

(`print_file` reads the file with `dharafs_read` and prints its bytes; see
the full file.)

Three `use` lines choose the parts:

1. `src/lib.vani` — the filesystem (the basic *entry point*).
2. `test/host_stubs.vani` — the **seams** to the outside world: reading and
   writing a block, allocating memory, a clock, printing. Here they work on
   an in-memory disk; on a device you write your own
   ([Porting](../advanced/01_porting.md)).
3. `runtime/dharafs_crypto_off.vani` — no media encryption.

`dharafs_init` mounts. On a disk it cannot recover instantly it starts a
background scan and returns at once; a program without a scheduler simply
drives that scan to the end, as here.

## Run it

```sh
$ vanic run tutorials/examples/01_hello.vani --backend=c
/config/name:
  sensor-7
/config/rate after the update:
  20
files under /config:
  /config/name
  /config/rate
/config/rate after delete:
  (not found)
```

Next: [the file API](03_file_api.md).
