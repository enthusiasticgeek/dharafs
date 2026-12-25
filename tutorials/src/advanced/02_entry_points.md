# Entry points: encryption, verified I/O, the request queue

The filesystem core is always the same; an *entry point* is a small file
that adds optional parts. Pick one `use`:

| `use` | Media encryption | Verified I/O | Request queue |
|---|:---:|:---:|:---:|
| `src/lib.vani` (Tier 1) | your hook (or off) | – | – |
| `src/lib_encrypted.vani` | built in | – | – |
| `src/lib_verified.vani` | your hook | built in | – |
| `src/lib_queued.vani` | your hook | – | built in |
| `src/lib_tier2.vani` (Tier 2) | built in | built in | – |
| `src/lib_tier3.vani` (Tier 3) | built in | built in | built in |

## Which one?

- **Tier 1** when the files only need to survive power cuts: the medium
  stays inside the device and one task writes at a time.
- **Tier 2** when the medium can leave your hands (an SD card someone can
  pull and read on a PC) or a file must not change unnoticed.
- **Tier 3** when several tasks of different priorities write and the
  urgent ones must not wait behind routine ones.

Each costs a little more code and RAM than the one before and needs one
more thing from you: Tier 2 a key, Tier 3 your scheduler's idea of who is
calling. The two programs below run on your PC (an in-memory disk) and are
checked on both backends by `sh test/run_examples.sh`, so the output shown
here is what they print.

## Tier 2: encryption and verified I/O

`tutorials/examples/04_tier2_encrypted.vani`:

```sh
vanic run tutorials/examples/04_tier2_encrypted.vani --backend=c
```

The interesting parts:

```vani
use "../../src/lib_tier2.vani";
...
assert dharafs_crypto_key_init("example-passphrase-from-your-key-store", "device-serial-0007", 20000) == 0;
let _ = dharafs_crypto_set_enabled(1 as u32);
assert dharafs_append("/keys/wifi", "correct-horse-battery-staple") == 0;
```

The key comes from PBKDF2-HMAC-SHA256 over a passphrase and a salt. On a
device both come from its key store (a secure element, OTP fuses, a
provisioning step), never from the source code; more iterations make
guessing slower. From then on every block is sealed with
ChaCha20-Poly1305 on its way to the medium, and files read and write as
before:

```text
read back: correct-horse-battery-staple
written:      41414141414141414141414141414141
on the card:  8d95def997df554adf891fab5bf642eb
read through: 41414141414141414141414141414141
```

The program writes a block of `A`s through the encrypting layer and reads
the medium below it: ciphertext. Then it flips one bit on the "card":

```text
one flipped bit on the card: block refused (tamper detected)
```

A changed block fails its authentication tag and is refused; it is never
decrypted into garbage. (Inside the log, BCH ECC corrects up to 8 flipped
bits from bit rot first; a deliberate change beyond that, or any change
the ECC parity does not cover, ends at the tag.)

Verified I/O keeps a SHA-256 digest beside a file:

```vani
assert dharafs_write_verified("/config/limits", "max_temp=85") == 0;
let vn: i64 = dharafs_read_verified("/config/limits", buf);
assert dharafs_append("/config/limits", "max_temp=999") == 0;   // a change that bypasses the digest
let bad: i64 = dharafs_read_verified("/config/limits", buf);    // -3
```

```text
verified read: max_temp=85
changed behind the digest: verified read returns -3
```

Use it for files whose content controls hardware or decides trust. A
plain `dharafs_read` would have returned `max_temp=999`.

## Tier 3: the request queue

`tutorials/examples/05_tier3_queue.vani`. The queue asks your scheduler
who is calling, through two functions you define:

```vani
fn current_task_get() -> u32 { ... }    // your scheduler's current task id
fn current_eff_prio() -> u32 { ... }    // its effective priority, 0 = most urgent
```

On a PC there is no scheduler, so the example answers them from a variable
and plays two tasks: a data logger (priority 6) queues three records, a
safety task (priority 1) queues an alarm, the logger queues one more:

```vani
let _ = be_task(3 as u32, 6 as u32);
assert dharafs_queue_submit("/log/t1", "21.5C") >= 0;
...
let _ = be_task(1 as u32, 1 as u32);
assert dharafs_queue_submit("/alarm", "overtemp at 21:04") >= 0;
```

A background writer calls `dharafs_queue_dispatch_one()`, one request per
call, most urgent first, ties in submission order:

```text
after one dispatch:
  /alarm = overtemp at 21:04
  /log/t1 not written yet (lower priority)
after the queue drained:
  /log/t1 = 21.5C
  /log/t2 = 21.6C
  /log/t3 = 21.4C
  /log/t4 = 21.7C
10 submits with nothing draining, refused: 0x00000002 (the queue holds 8)
```

The alarm went first although it was queued fourth. When the queue is
full, a submit is refused at once instead of blocking the caller: the
task decides what to do (retry later, drop a routine record), and a
real-time task never waits for the medium. On a device, the writer is a
low-priority task that drains the queue; without a scheduler, stub the two
functions to constants and the queue is plain FIFO.

## Your own combination

Each entry point is a few `use` lines. Want encryption and the queue but
not verified I/O? Copy `src/lib_tier3.vani`, drop the verified-I/O line,
and add `runtime/` files accordingly.

Next: [hardening](03_hardening.md).
